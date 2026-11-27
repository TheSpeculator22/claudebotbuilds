#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PannerEngine.h"
#include <atomic>

namespace ids
{
    inline const juce::String detector  = "detector",  attack   = "attack",   release = "release",
                              sens      = "sens",      thresh   = "thresh",   range   = "range",
                              curve     = "curve",     motion   = "motion",   rate    = "rate",
                              transient = "transient", startL   = "startL",   endL    = "endL",
                              startR    = "startR",    endR     = "endR",     invert  = "invert",
                              glide     = "glide",     panLaw   = "panLaw",   mix     = "mix",
                              output    = "output",    useSide  = "sidechain";
}


class KineticPannerProcessor : public juce::AudioProcessor
{
public:
    KineticPannerProcessor();
    ~KineticPannerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // UI telemetry (written on audio thread, read by editor timer)
    std::atomic<float> uiEnergy { 0.0f };
    std::atomic<float> uiPos[2] { { 0.0f }, { 0.0f } };
    std::atomic<int>   uiNumInputs { 2 };

private:
    kp::PannerParams readParams() const;
    kp::PannerEngine engine;
    juce::AudioBuffer<float> inCopy;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KineticPannerProcessor)
};
