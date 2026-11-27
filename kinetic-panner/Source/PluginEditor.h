#pragma once

#include "PluginProcessor.h"
#include <deque>
#include <map>

class KineticLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KineticLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// Shows the stereo field, each channel's path, the live positions with a fading trail,
// and an energy meter.
class StageView : public juce::Component, private juce::Timer
{
public:
    explicit StageView (KineticPannerProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    KineticPannerProcessor& proc;
    struct Sample { float energy, l, r; };
    std::deque<Sample> history;
};

class KineticPannerEditor : public juce::AudioProcessorEditor
{
public:
    explicit KineticPannerEditor (KineticPannerProcessor&);
    ~KineticPannerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<SliderAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label    label;
        std::unique_ptr<ComboAttachment> attachment;
    };

    Knob& addKnob (const juce::String& paramId, const juce::String& name);
    Choice& addChoice (const juce::String& paramId, const juce::String& name);
    void updateEnablement();

    KineticPannerProcessor& proc;
    KineticLookAndFeel lnf;
    StageView stage;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Choice>> choices;
    juce::ToggleButton invertButton { "Invert" }, sidechainButton { "Sidechain" };
    std::unique_ptr<ButtonAttachment> invertAttachment, sidechainAttachment;

    std::map<juce::String, Knob*> knobById;
    std::map<juce::String, Choice*> choiceById;

    struct Group { juce::String title; juce::Rectangle<int> bounds; };
    std::vector<Group> groups;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KineticPannerEditor)
};
