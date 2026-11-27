#include "PluginProcessor.h"
#include "PluginEditor.h"


static juce::String pctToPan (float v, int)
{
    const int p = juce::roundToInt (v * 100.0f);
    if (p == 0) return "C";
    return juce::String (std::abs (p)) + (p < 0 ? "L" : "R");
}

static juce::AudioParameterFloatAttributes fmt (const juce::String& unit, int decimals)
{
    return juce::AudioParameterFloatAttributes()
        .withLabel (unit)
        .withStringFromValueFunction ([unit, decimals] (float v, int)
        {
            const int d = (unit == "ms" && v >= 100.0f) ? 0 : decimals;
            return juce::String (v, d) + (unit.isEmpty() ? "" : " " + unit);
        });
}

juce::AudioProcessorValueTreeState::ParameterLayout KineticPannerProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto msRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };
    auto panAttr = AudioParameterFloatAttributes().withStringFromValueFunction (pctToPan);

    // Detector
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::detector, 1 }, "Detector", StringArray { "Peak", "RMS" }, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::attack, 1 },  "Attack",  msRange (0.1f, 500.0f, 20.0f),   10.0f, fmt ("ms", 1)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::release, 1 }, "Release", msRange (5.0f, 3000.0f, 200.0f), 150.0f, fmt ("ms", 1)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::sens, 1 },    "Sensitivity", NormalisableRange<float> (-24.0f, 24.0f), 0.0f, fmt ("dB", 1)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::thresh, 1 },  "Threshold",   NormalisableRange<float> (-80.0f, 0.0f), -40.0f, fmt ("dB", 1)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::range, 1 },   "Range",       NormalisableRange<float> (3.0f, 80.0f), 34.0f, fmt ("dB", 1)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::curve, 1 },   "Curve",       NormalisableRange<float> (-1.0f, 1.0f), 0.0f, fmt ("", 2)));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ids::useSide, 1 }, "Sidechain",   false));

    // Motion
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::motion, 1 }, "Motion", StringArray { "Follow", "Travel", "Flip" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::rate, 1 },      "Travel Rate", msRange (0.05f, 20.0f, 2.0f), 2.0f, fmt ("Hz", 2)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::transient, 1 }, "Hit Sensitivity", NormalisableRange<float> (1.0f, 24.0f), 6.0f, fmt ("dB", 1)));

    // Paths
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::startL, 1 }, "L Path Start", NormalisableRange<float> (-1.0f, 1.0f), -0.2f, panAttr));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::endL, 1 },   "L Path End",   NormalisableRange<float> (-1.0f, 1.0f), -1.0f, panAttr));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::startR, 1 }, "R Path Start", NormalisableRange<float> (-1.0f, 1.0f),  0.2f, panAttr));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::endR, 1 },   "R Path End",   NormalisableRange<float> (-1.0f, 1.0f),  1.0f, panAttr));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ids::invert, 1 }, "Invert", false));

    // Output
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::glide, 1 },  "Glide",  msRange (0.0f, 1000.0f, 60.0f), 30.0f, fmt ("ms", 1)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::panLaw, 1 }, "Pan Law", StringArray { "-3 dB", "-4.5 dB", "-6 dB" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::mix, 1 },    "Mix",    NormalisableRange<float> (0.0f, 100.0f), 100.0f, fmt ("%", 0)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::output, 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f), 0.0f, fmt ("dB", 1)));

    return { p.begin(), p.end() };
}

KineticPannerProcessor::KineticPannerProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool KineticPannerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void KineticPannerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    inCopy.setSize (2, juce::jmax (1, samplesPerBlock));
    engine.setParams (readParams());
    engine.prepare (sampleRate);
}

kp::PannerParams KineticPannerProcessor::readParams() const
{
    auto v = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };

    kp::PannerParams p;
    p.detector        = (kp::DetectorMode) (int) v (ids::detector);
    p.attackMs        = v (ids::attack);
    p.releaseMs       = v (ids::release);
    p.sensitivityDb   = v (ids::sens);
    p.thresholdDb     = v (ids::thresh);
    p.rangeDb         = v (ids::range);
    p.curve           = v (ids::curve);
    p.motion          = (kp::MotionMode) (int) v (ids::motion);
    p.travelRateHz    = v (ids::rate);
    p.transientSensDb = v (ids::transient);
    p.pathStart[0]    = v (ids::startL);
    p.pathEnd[0]      = v (ids::endL);
    p.pathStart[1]    = v (ids::startR);
    p.pathEnd[1]      = v (ids::endR);
    p.invert          = v (ids::invert) > 0.5f;
    p.glideMs         = v (ids::glide);
    p.panLaw          = (kp::PanLaw) (int) v (ids::panLaw);
    p.mix             = v (ids::mix) * 0.01f;
    p.outputGainDb    = v (ids::output);
    return p;
}

void KineticPannerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    engine.setParams (readParams());

    auto mainIn  = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const int numIn = juce::jlimit (1, 2, mainIn.getNumChannels());
    const int n = buffer.getNumSamples();

    // Copy main input so the engine can read while writing in place.
    // (Output channel 1 may alias input channel 1, and mono-in needs channel 0 kept.)
    inCopy.setSize (2, n, false, false, true);
    for (int c = 0; c < numIn; ++c) inCopy.copyFrom (c, 0, mainIn, c, 0, n);

    const float* side[2] = { nullptr, nullptr };
    int numSide = 0;
    const bool useSide = apvts.getRawParameterValue (ids::useSide)->load() > 0.5f;
    if (useSide && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        numSide = juce::jmin (2, sc.getNumChannels());
        for (int c = 0; c < numSide; ++c) side[c] = sc.getReadPointer (c);
    }

    const float* ins[2] = { inCopy.getReadPointer (0), inCopy.getReadPointer (numIn > 1 ? 1 : 0) };
    float* outs[2] = { mainOut.getWritePointer (0), mainOut.getWritePointer (1) };

    engine.process (ins, numIn, outs, numSide > 0 ? side : nullptr, numSide, n);

    uiEnergy.store (engine.getEnergy());
    uiPos[0].store (engine.getPosition (0));
    uiPos[1].store (engine.getPosition (1));
    uiNumInputs.store (numIn);
}

void KineticPannerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KineticPannerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KineticPannerProcessor();
}
