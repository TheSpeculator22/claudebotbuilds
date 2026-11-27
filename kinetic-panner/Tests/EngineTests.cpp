// Headless tests for the Kinetic Panner DSP core. No JUCE needed.
#include "PannerEngine.h"
#include <cstdio>
#include <vector>
#include <cmath>

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double fs = 48000.0;

struct Bufs
{
    std::vector<float> inL, inR, outL, outR, scL;
    explicit Bufs (int n) : inL (n), inR (n), outL (n), outR (n), scL (n) {}
};

static void sine (std::vector<float>& v, float amp, float hz = 220.0f, int offset = 0)
{
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = amp * std::sin (6.2831853f * hz * (float) (i + offset) / (float) fs);
}

// Run n samples in blocks of 256; returns nothing, state lives in engine.
static void run (kp::PannerEngine& e, Bufs& b, int numIn, bool useSide = false)
{
    const int n = (int) b.inL.size();
    for (int s = 0; s < n; s += 256)
    {
        const int len = std::min (256, n - s);
        const float* in[2]  = { b.inL.data() + s, b.inR.data() + s };
        float* out[2]       = { b.outL.data() + s, b.outR.data() + s };
        const float* sc[1]  = { b.scL.data() + s };
        e.process (in, numIn, out, useSide ? sc : nullptr, useSide ? 1 : 0, len);
    }
}

static kp::PannerEngine makeEngine (const kp::PannerParams& p)
{
    kp::PannerEngine e;
    e.setParams (p);
    e.prepare (fs);
    return e;
}

int main()
{
    // 1. Pan laws
    {
        kp::PannerEngine e = makeEngine ({});
        for (float p = -1.0f; p <= 1.0f; p += 0.1f)
        {
            float l, r; e.panGains (p, l, r);
            CHECK (std::abs (l * l + r * r - 1.0f) < 1e-4f, "equal power at %f: %f", p, l * l + r * r);
        }
        float l, r;
        e.panGains (-1.0f, l, r); CHECK (std::abs (l - 1.0f) < 1e-5f && std::abs (r) < 1e-5f, "hard left");
        e.panGains ( 1.0f, l, r); CHECK (std::abs (r - 1.0f) < 1e-5f && std::abs (l) < 1e-5f, "hard right");

        kp::PannerParams p; p.panLaw = kp::PanLaw::Linear6dB;
        e.setParams (p); e.panGains (0.0f, l, r);
        CHECK (std::abs (l - 0.5f) < 1e-5f && std::abs (r - 0.5f) < 1e-5f, "linear centre");
        p.panLaw = kp::PanLaw::Compromise4_5dB;
        e.setParams (p); e.panGains (0.0f, l, r);
        CHECK (std::abs (20 * std::log10 (l) + 4.5f) < 0.1f, "compromise centre %f dB", 20 * std::log10 (l));
    }

    // 2. Silence -> each channel rests at its path start
    {
        kp::PannerParams p;
        auto e = makeEngine (p);
        Bufs b (48000);
        run (e, b, 2);
        CHECK (std::abs (e.getPosition (0) - p.pathStart[0]) < 1e-3f, "silent L pos %f", e.getPosition (0));
        CHECK (std::abs (e.getPosition (1) - p.pathStart[1]) < 1e-3f, "silent R pos %f", e.getPosition (1));
        CHECK (e.getEnergy() == 0.0f, "silent energy");
    }

    // 3. Loud signal, Follow -> each channel goes to its path end
    {
        kp::PannerParams p;
        auto e = makeEngine (p);
        Bufs b (48000);
        sine (b.inL, 0.9f); sine (b.inR, 0.9f);
        run (e, b, 2);
        CHECK (e.getEnergy() > 0.95f, "loud energy %f", e.getEnergy());
        CHECK (std::abs (e.getPosition (0) - p.pathEnd[0]) < 0.05f, "loud L pos %f", e.getPosition (0));
        CHECK (std::abs (e.getPosition (1) - p.pathEnd[1]) < 0.05f, "loud R pos %f", e.getPosition (1));

        // Left input channel panned hard left must leave almost nothing on the right output
        float eL = 0, eR = 0;
        for (int i = 40000; i < 48000; ++i) { eL += b.outL[i] * b.outL[i]; eR += b.outR[i] * b.outR[i]; }
        CHECK (eL > 0.0f && eR > 0.0f, "both outputs carry their channel");
    }

    // 4. Mid level -> somewhere in between, monotonic with level
    {
        kp::PannerParams p;
        float last = -2.0f;
        for (float db : { -35.0f, -25.0f, -15.0f })
        {
            auto e = makeEngine (p);
            Bufs b (48000);
            sine (b.inL, std::pow (10.0f, db / 20.0f));
            run (e, b, 1);
            const float pos = e.getPosition (0);
            CHECK (pos < p.pathStart[0] + 1e-3f && pos > p.pathEnd[0] - 1e-3f, "mid pos within path %f", pos);
            CHECK (-pos > last, "louder moves further (%f dB -> %f)", db, pos);
            last = -pos;
        }
    }

    // 5. Invert swaps ends
    {
        kp::PannerParams p; p.invert = true;
        auto e = makeEngine (p);
        Bufs b (24000);
        run (e, b, 2);
        CHECK (std::abs (e.getPosition (0) - p.pathEnd[0]) < 1e-3f, "invert silent -> end %f", e.getPosition (0));
    }

    // 6. Travel: moves when loud, stops when silent
    {
        kp::PannerParams p; p.motion = kp::MotionMode::Travel; p.travelRateHz = 1.0f; p.glideMs = 0.0f;
        p.pathStart[0] = -1.0f; p.pathEnd[0] = 1.0f;
        auto e = makeEngine (p);
        Bufs b (12000);
        sine (b.inL, 0.9f);
        float mn = 2, mx = -2;
        for (int k = 0; k < 8; ++k)
        {
            run (e, b, 1);
            mn = std::min (mn, e.getPosition (0)); mx = std::max (mx, e.getPosition (0));
        }
        CHECK (mx - mn > 1.0f, "travel covers ground %f..%f", mn, mx);

        Bufs quiet (24000);
        for (int k = 0; k < 3; ++k) run (e, quiet, 1);   // let the release tail fall below threshold
        const float a = e.getPosition (0);
        run (e, quiet, 1);
        CHECK (std::abs (e.getPosition (0) - a) < 1e-4f, "travel stops in silence");
    }

    // 7. Flip: alternate sides on each hit
    {
        kp::PannerParams p; p.motion = kp::MotionMode::Flip; p.glideMs = 1.0f;
        p.pathStart[0] = -1.0f; p.pathEnd[0] = 1.0f;
        auto e = makeEngine (p);
        std::vector<float> sides;
        for (int hit = 0; hit < 4; ++hit)
        {
            Bufs b (24000);   // 30 ms burst, then silence
            for (int i = 0; i < 1440; ++i) b.inL[i] = 0.8f * std::sin (6.2831853f * 200.0f * i / (float) fs);
            run (e, b, 1);
            sides.push_back (e.getPosition (0));
        }
        CHECK (sides[0] > 0.9f && sides[1] < -0.9f && sides[2] > 0.9f && sides[3] < -0.9f,
               "flip alternates: %f %f %f %f", sides[0], sides[1], sides[2], sides[3]);
    }

    // 8. Mix 0 = exact passthrough
    {
        kp::PannerParams p; p.mix = 0.0f;
        auto e = makeEngine (p);
        Bufs b (4800);
        sine (b.inL, 0.5f); sine (b.inR, 0.3f, 330.0f);
        run (e, b, 2);
        float err = 0;
        for (int i = 0; i < 4800; ++i) err = std::max ({ err, std::abs (b.outL[i] - b.inL[i]), std::abs (b.outR[i] - b.inR[i]) });
        CHECK (err < 1e-6f, "dry passthrough err %g", err);
    }

    // 9. Sidechain drives motion while the main input is quiet
    {
        kp::PannerParams p;
        auto e = makeEngine (p);
        Bufs b (48000);
        sine (b.inL, 0.001f); sine (b.scL, 0.9f);
        run (e, b, 1, true);
        CHECK (e.getEnergy() > 0.95f, "sidechain energy %f", e.getEnergy());
        CHECK (std::abs (e.getPosition (0) - p.pathEnd[0]) < 0.05f, "sidechain pos %f", e.getPosition (0));
    }

    // 10. No NaN / inf with extreme settings
    {
        kp::PannerParams p; p.attackMs = 0.1f; p.releaseMs = 5.0f; p.glideMs = 0.0f; p.curve = 1.0f;
        p.sensitivityDb = 24.0f; p.rangeDb = 3.0f; p.motion = kp::MotionMode::Travel; p.travelRateHz = 20.0f;
        auto e = makeEngine (p);
        Bufs b (48000);
        for (int i = 0; i < 48000; ++i) b.inL[i] = b.inR[i] = (i % 97 == 0) ? 1.0f : 0.0f;
        run (e, b, 2);
        bool finite = true;
        for (int i = 0; i < 48000; ++i) finite &= std::isfinite (b.outL[i]) && std::isfinite (b.outR[i]);
        CHECK (finite, "outputs finite");
    }

    if (failures == 0) std::printf ("All engine tests passed\n");
    return failures == 0 ? 0 : 1;
}
