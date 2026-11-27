#pragma once

// Kinetic Panner DSP core.
// Plain C++ (no JUCE dependency) so it can be unit-tested headless.
//
// Signal flow per sample:
//   detector input (main or sidechain) -> level follower (peak/RMS, attack/release)
//   -> energy 0..1 (threshold + range + curve)  ----------------------+
//   -> transient detector (fast vs slow envelope)                     |
//                                                                     v
//   motion mode (Follow / Travel / Flip) -> per-channel position along its own path
//   -> glide smoothing -> pan law -> stereo out, dry/wet mix, output gain

#include <array>
#include <cmath>
#include <algorithm>

namespace kp
{

enum class DetectorMode { Peak = 0, RMS = 1 };
enum class MotionMode   { Follow = 0, Travel = 1, Flip = 2 };
enum class PanLaw       { EqualPower3dB = 0, Compromise4_5dB = 1, Linear6dB = 2 };

struct PannerParams
{
    DetectorMode detector = DetectorMode::RMS;
    float attackMs        = 10.0f;
    float releaseMs       = 150.0f;
    float sensitivityDb   = 0.0f;    // gain applied to detector input
    float thresholdDb     = -40.0f;  // level where energy starts rising
    float rangeDb         = 34.0f;   // dB above threshold that reaches full energy
    float curve           = 0.0f;    // -1..1  (<0 = reacts early, >0 = reacts late)

    MotionMode motion     = MotionMode::Follow;
    float travelRateHz    = 2.0f;    // Travel: cycles/sec at full energy
    float transientSensDb = 6.0f;    // Flip: fast-vs-slow difference that counts as a hit

    // Independent path per input channel, -1 (hard left) .. +1 (hard right)
    float pathStart[2]    = { -0.2f,  0.2f };
    float pathEnd[2]      = { -1.0f,  1.0f };
    bool  invert          = false;   // swap which end quiet/loud maps to

    float glideMs         = 30.0f;
    PanLaw panLaw         = PanLaw::EqualPower3dB;
    float mix             = 1.0f;    // 0 dry .. 1 wet
    float outputGainDb    = 0.0f;
};

class PannerEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = (float) std::max (1.0, sampleRate);
        updateCoefficients();
        reset();
    }

    void reset()
    {
        env = 0.0f; rmsState = 0.0f;
        fastEnvDb = slowEnvDb = -120.0f;
        energy = 0.0f;
        travelPhase = 0.0f;
        flipState = false;
        holdoffSamples = 0;
        pos[0] = pos[1] = 0.0f;
        posInitialised = false;
    }

    void setParams (const PannerParams& p) { params = p; updateCoefficients(); }
    const PannerParams& getParams() const  { return params; }

    // Process a block. in[ch] may alias out[ch].
    // numIn: 1 or 2 input channels. out is always 2 channels.
    // sidechain: optional mono/stereo detector input (nullptr = use main input).
    void process (const float* const* in, int numIn,
                  float* const* out,
                  const float* const* sidechain, int numSide,
                  int numSamples)
    {
        numIn = std::clamp (numIn, 1, 2);
        const float outGain = dbToGain (params.outputGainDb);
        const float sensGain = dbToGain (params.sensitivityDb);
        const float wet = std::clamp (params.mix, 0.0f, 1.0f);
        const float dry = 1.0f - wet;

        if (! posInitialised)
        {
            for (int c = 0; c < 2; ++c) pos[c] = targetFor (c, 0.0f);
            posInitialised = true;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            // ---- detector input ----
            float d = 0.0f;
            if (sidechain != nullptr && numSide > 0)
                for (int c = 0; c < numSide; ++c) d = std::max (d, std::abs (sidechain[c][i]));
            else
                for (int c = 0; c < numIn; ++c) d = std::max (d, std::abs (in[c][i]));
            d *= sensGain;

            const float level = followLevel (d);
            const float levelDb = gainToDb (level);

            // ---- energy 0..1 ----
            float e = (levelDb - params.thresholdDb) / std::max (1.0f, params.rangeDb);
            e = std::clamp (e, 0.0f, 1.0f);
            e = applyCurve (e, params.curve);
            energy = e;

            // ---- transient detector (Flip mode) ----
            const float dDb = gainToDb (d);
            fastEnvDb += (dDb > fastEnvDb ? fastAtt : fastRel) * (dDb - fastEnvDb);
            slowEnvDb += (dDb > slowEnvDb ? slowAtt : slowRel) * (dDb - slowEnvDb);
            bool onset = false;
            if (holdoffSamples > 0) --holdoffSamples;
            else if (fastEnvDb - slowEnvDb > params.transientSensDb && levelDb > params.thresholdDb)
            {
                onset = true;
                holdoffSamples = (int) (0.06f * fs);
            }

            // ---- motion: normalised position t (0 = path start, 1 = path end) ----
            float t = 0.0f;
            switch (params.motion)
            {
                case MotionMode::Follow:
                    t = e;
                    break;
                case MotionMode::Travel:
                {
                    travelPhase += e * params.travelRateHz / fs;
                    travelPhase -= std::floor (travelPhase);
                    // triangle: 0 -> 1 -> 0 over one cycle (ping-pong along the path)
                    t = travelPhase < 0.5f ? travelPhase * 2.0f : 2.0f - travelPhase * 2.0f;
                    break;
                }
                case MotionMode::Flip:
                    if (onset) flipState = ! flipState;
                    t = flipState ? 1.0f : 0.0f;
                    break;
            }
            if (params.invert) t = 1.0f - t;

            // ---- per-channel glide + pan ----
            float wetL = 0.0f, wetR = 0.0f;
            for (int c = 0; c < numIn; ++c)
            {
                pos[c] += glideCoef * (targetFor (c, t) - pos[c]);
                float gl, gr;
                panGains (pos[c], gl, gr);
                const float x = in[c][i];
                wetL += x * gl;
                wetR += x * gr;
            }
            if (numIn == 1) pos[1] = pos[0];

            const float dryL = in[0][i];
            const float dryR = in[numIn > 1 ? 1 : 0][i];
            out[0][i] = (dry * dryL + wet * wetL) * outGain;
            out[1][i] = (dry * dryR + wet * wetR) * outGain;
        }
    }

    // For the UI / tests.
    float getEnergy() const           { return energy; }
    float getPosition (int ch) const  { return pos[std::clamp (ch, 0, 1)]; }

    // Gains for a position -1..1 under the current pan law.
    void panGains (float p, float& gl, float& gr) const
    {
        p = std::clamp (p, -1.0f, 1.0f);
        gl = gr = 0.0f;
        const float x = (p + 1.0f) * 0.5f;                // 0..1
        const float halfPi = 1.57079632679f;
        switch (params.panLaw)
        {
            case PanLaw::EqualPower3dB:
                gl = std::cos (x * halfPi); gr = std::sin (x * halfPi); break;
            case PanLaw::Linear6dB:
                gl = 1.0f - x; gr = x; break;
            case PanLaw::Compromise4_5dB:
                gl = std::sqrt ((1.0f - x) * std::cos (x * halfPi));
                gr = std::sqrt (x * std::sin (x * halfPi)); break;
        }
    }

private:
    float targetFor (int ch, float t) const
    {
        const float a = params.pathStart[ch], b = params.pathEnd[ch];
        return a + (b - a) * t;
    }

    float followLevel (float d)
    {
        if (params.detector == DetectorMode::RMS)
        {
            rmsState += rmsCoef * (d * d - rmsState);
            d = std::sqrt (std::max (0.0f, rmsState));
        }
        env += (d > env ? attCoef : relCoef) * (d - env);
        return env;
    }

    static float applyCurve (float e, float curve)
    {
        // curve -1..1 -> exponent 1/4 .. 4
        const float expo = std::pow (4.0f, std::clamp (curve, -1.0f, 1.0f));
        return std::pow (e, expo);
    }

    float coefFor (float ms) const
    {
        const float s = std::max (0.0001f, ms * 0.001f);
        return 1.0f - std::exp (-1.0f / (s * fs));
    }

    void updateCoefficients()
    {
        attCoef   = coefFor (params.attackMs);
        relCoef   = coefFor (params.releaseMs);
        rmsCoef   = coefFor (10.0f);
        glideCoef = params.glideMs <= 0.0f ? 1.0f : coefFor (params.glideMs);
        fastAtt = coefFor (0.5f);  fastRel = coefFor (30.0f);
        slowAtt = coefFor (25.0f); slowRel = coefFor (250.0f);
    }

    static float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
    static float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }

    PannerParams params;
    float fs = 48000.0f;
    float attCoef = 0, relCoef = 0, rmsCoef = 0, glideCoef = 1;
    float fastAtt = 0, fastRel = 0, slowAtt = 0, slowRel = 0;

    float env = 0, rmsState = 0, fastEnvDb = -120, slowEnvDb = -120;
    float energy = 0, travelPhase = 0;
    bool  flipState = false;
    int   holdoffSamples = 0;
    float pos[2] { 0, 0 };
    bool  posInitialised = false;
};

} // namespace kp
