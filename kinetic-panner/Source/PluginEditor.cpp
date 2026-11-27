#include "PluginEditor.h"

namespace colours
{
    const juce::Colour bg      { 0xff14161b };
    const juce::Colour panel   { 0xff1d2027 };
    const juce::Colour outline { 0xff2c313b };
    const juce::Colour text    { 0xffd6dae3 };
    const juce::Colour dim     { 0xff7d8596 };
    const juce::Colour accent  { 0xfff2a541 };   // energy / amber
    const juce::Colour chL     { 0xff4fc3f7 };   // left input channel
    const juce::Colour chR     { 0xffef6f8f };   // right input channel
}

//==============================================================================
KineticLookAndFeel::KineticLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, colours::accent.withAlpha (0.4f));
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    setColour (juce::Label::textColourId, colours::dim);
    setColour (juce::ComboBox::backgroundColourId, colours::panel);
    setColour (juce::ComboBox::outlineColourId, colours::outline);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::arrowColourId, colours::accent);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha (0.3f));
    setColour (juce::ToggleButton::textColourId, colours::text);
    setColour (juce::ToggleButton::tickColourId, colours::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, colours::dim);
}

void KineticLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float track = 3.5f;

    auto arcColour = s.isEnabled() ? colours::accent : colours::dim;
    if (s.getProperties().contains ("arcColour"))
        arcColour = juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["arcColour"]);
    if (! s.isEnabled()) arcColour = colours::dim.withAlpha (0.5f);

    juce::Path bgArc;
    bgArc.addCentredArc (centre.x, centre.y, radius - track, radius - track, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::outline);
    g.strokePath (bgArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Bipolar sliders draw from the centre.
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    juce::Path valArc;
    valArc.addCentredArc (centre.x, centre.y, radius - track, radius - track, 0.0f,
                          juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (arcColour);
    g.strokePath (valArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (colours::panel.brighter (0.15f));
    g.fillEllipse (juce::Rectangle<float> (radius * 1.3f, radius * 1.3f).withCentre (centre));
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -radius * 0.62f, 3.0f, radius * 0.32f, 1.5f);
    g.setColour (colours::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

//==============================================================================
StageView::StageView (KineticPannerProcessor& p) : proc (p) { startTimerHz (60); }

void StageView::timerCallback()
{
    history.push_back ({ proc.uiEnergy.load(), proc.uiPos[0].load(), proc.uiPos[1].load() });
    while (history.size() > 90) history.pop_front();
    repaint();
}

void StageView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);

    // Energy meter on the left
    auto meter = area.removeFromLeft (46.0f).reduced (14.0f, 16.0f);
    const float e = history.empty() ? 0.0f : history.back().energy;
    g.setColour (colours::outline);
    g.fillRoundedRectangle (meter, 3.0f);
    g.setColour (colours::accent);
    g.fillRoundedRectangle (meter.withTop (meter.getBottom() - meter.getHeight() * e), 3.0f);

    // Stage: horizontal L..R field, time scrolls downward (newest at top)
    auto stage = area.reduced (24.0f, 16.0f);
    const bool stereoIn = proc.uiNumInputs.load() > 1;
    auto xFor = [&] (float pan) { return stage.getX() + (pan + 1.0f) * 0.5f * stage.getWidth(); };

    g.setColour (colours::outline);
    for (float p : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
        g.drawVerticalLine ((int) xFor (p), stage.getY() + 18.0f, stage.getBottom());
    g.setColour (colours::dim);
    g.setFont (12.0f);
    g.drawText ("L", juce::Rectangle<float> (xFor (-1.0f) - 10, stage.getY(), 20, 14), juce::Justification::centred);
    g.drawText ("C", juce::Rectangle<float> (xFor (0.0f) - 10,  stage.getY(), 20, 14), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (xFor (1.0f) - 10,  stage.getY(), 20, 14), juce::Justification::centred);

    const float laneTop = stage.getY() + 24.0f;
    const float laneH = stage.getBottom() - laneTop;

    // Path ranges for each channel (start -> end), drawn as rails
    auto& s = proc.apvts;
    auto drawRail = [&] (const juce::String& a, const juce::String& b, juce::Colour c, float y)
    {
        const float x1 = xFor (s.getRawParameterValue (a)->load());
        const float x2 = xFor (s.getRawParameterValue (b)->load());
        g.setColour (c.withAlpha (0.35f));
        g.drawLine (x1, y, x2, y, 4.0f);
        g.setColour (c);
        g.drawEllipse (juce::Rectangle<float> (8, 8).withCentre ({ x1, y }), 1.5f);   // start = hollow
        g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre ({ x2, y }));         // end   = filled
    };
    drawRail (ids::startL, ids::endL, colours::chL, laneTop);
    if (stereoIn) drawRail (ids::startR, ids::endR, colours::chR, laneTop + 10.0f);

    // Trails (newest at top, scrolling down)
    const int n = (int) history.size();
    for (int ch = 0; ch < (stereoIn ? 2 : 1); ++ch)
    {
        const auto col = ch == 0 ? colours::chL : colours::chR;
        juce::Path trail;
        for (int i = n - 1; i >= 0; --i)
        {
            const auto& h = history[(size_t) i];
            const float x = xFor (ch == 0 ? h.l : h.r);
            const float y = laneTop + 20.0f + (float) (n - 1 - i) / 90.0f * (laneH - 20.0f);
            if (i == n - 1) trail.startNewSubPath (x, y); else trail.lineTo (x, y);
        }
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.9f), 0, laneTop + 20.0f,
                                                 col.withAlpha (0.0f), 0, stage.getBottom(), false));
        g.strokePath (trail, juce::PathStrokeType (2.0f));

        if (n > 0)
        {
            const auto& h = history.back();
            const float x = xFor (ch == 0 ? h.l : h.r);
            const float r = 7.0f + 6.0f * h.energy;
            g.setColour (col.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (r * 2.6f, r * 2.6f).withCentre ({ x, laneTop + 20.0f }));
            g.setColour (col);
            g.fillEllipse (juce::Rectangle<float> (r, r).withCentre ({ x, laneTop + 20.0f }));
        }
    }
}

//==============================================================================
KineticPannerEditor::KineticPannerEditor (KineticPannerProcessor& p)
    : AudioProcessorEditor (&p), proc (p), stage (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (stage);

    addChoice (ids::detector, "Detector");
    addKnob (ids::attack,  "Attack");
    addKnob (ids::release, "Release");
    addKnob (ids::sens,    "Sensitivity");
    addKnob (ids::thresh,  "Threshold");
    addKnob (ids::range,   "Range");
    addKnob (ids::curve,   "Curve");

    addChoice (ids::motion, "Motion");
    addKnob (ids::rate,      "Travel Rate");
    addKnob (ids::transient, "Hit Sens");
    addKnob (ids::glide,     "Glide");

    addKnob (ids::startL, "L Start").slider.getProperties().set ("arcColour", (juce::int64) colours::chL.getARGB());
    addKnob (ids::endL,   "L End").slider.getProperties().set ("arcColour", (juce::int64) colours::chL.getARGB());
    addKnob (ids::startR, "R Start").slider.getProperties().set ("arcColour", (juce::int64) colours::chR.getARGB());
    addKnob (ids::endR,   "R End").slider.getProperties().set ("arcColour", (juce::int64) colours::chR.getARGB());

    addChoice (ids::panLaw, "Pan Law");
    addKnob (ids::mix,    "Mix");
    addKnob (ids::output, "Output");

    addAndMakeVisible (invertButton);
    addAndMakeVisible (sidechainButton);
    invertAttachment    = std::make_unique<ButtonAttachment> (proc.apvts, ids::invert, invertButton);
    sidechainAttachment = std::make_unique<ButtonAttachment> (proc.apvts, ids::useSide, sidechainButton);

    choiceById[ids::motion]->box.onChange = [this] { updateEnablement(); };
    updateEnablement();

    setSize (960, 560);
}

KineticPannerEditor::~KineticPannerEditor() { setLookAndFeel (nullptr); }

KineticPannerEditor::Knob& KineticPannerEditor::addKnob (const juce::String& id, const juce::String& name)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
    k->slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (
                                                   proc.apvts.getParameter (id)->getDefaultValue()));
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<SliderAttachment> (proc.apvts, id, k->slider);
    auto* raw = k.get();
    knobById[id] = raw;
    knobs.push_back (std::move (k));
    return *raw;
}

KineticPannerEditor::Choice& KineticPannerEditor::addChoice (const juce::String& id, const juce::String& name)
{
    auto c = std::make_unique<Choice>();
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->box.addItemList (param->choices, 1);
    c->label.setText (name, juce::dontSendNotification);
    c->label.setJustificationType (juce::Justification::centred);
    c->label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (c->box);
    addAndMakeVisible (c->label);
    c->attachment = std::make_unique<ComboAttachment> (proc.apvts, id, c->box);
    auto* raw = c.get();
    choiceById[id] = raw;
    choices.push_back (std::move (c));
    return *raw;
}

void KineticPannerEditor::updateEnablement()
{
    const int m = choiceById[ids::motion]->box.getSelectedItemIndex();
    knobById[ids::rate]->slider.setEnabled (m == 1);
    knobById[ids::transient]->slider.setEnabled (m == 2);
}

void KineticPannerEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg);

    auto header = getLocalBounds().removeFromTop (44).reduced (20, 0);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("KINETIC", header, juce::Justification::centredLeft);
    g.setColour (colours::accent);
    g.drawText ("PANNER", header.withTrimmedLeft (92), juce::Justification::centredLeft);
    g.setColour (colours::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("movement driven by signal energy", header, juce::Justification::centredRight);

    for (auto& grp : groups)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (grp.bounds.toFloat(), 6.0f);
        g.setColour (colours::dim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (grp.title, grp.bounds.withHeight (20).withTrimmedLeft (10), juce::Justification::centredLeft);
    }
}

void KineticPannerEditor::resized()
{
    groups.clear();
    auto area = getLocalBounds().reduced (16, 0);
    area.removeFromTop (44);
    stage.setBounds (area.removeFromTop (220));
    area.removeFromTop (12);

    const int rowH = 128, knobW = 84, choiceW = 104, gap = 10;

    auto placeKnob = [&] (juce::Rectangle<int>& r, const juce::String& id)
    {
        auto cell = r.removeFromLeft (knobW);
        auto* k = knobById[id];
        k->label.setBounds (cell.removeFromTop (16));
        k->slider.setBounds (cell);
    };
    auto placeChoice = [&] (juce::Rectangle<int>& r, const juce::String& id, juce::ToggleButton* toggle)
    {
        auto cell = r.removeFromLeft (choiceW).reduced (6, 0);
        auto* c = choiceById[id];
        c->label.setBounds (cell.removeFromTop (16));
        cell.removeFromTop (8);
        c->box.setBounds (cell.removeFromTop (26));
        if (toggle != nullptr)
        {
            cell.removeFromTop (14);
            toggle->setBounds (cell.removeFromTop (24));
        }
    };
    auto beginGroup = [&] (juce::Rectangle<int>& row, const juce::String& title, int width)
    {
        auto b = row.removeFromLeft (width);
        row.removeFromLeft (gap);
        groups.push_back ({ title, b });
        auto inner = b.reduced (6, 0);
        inner.removeFromTop (22);
        inner.removeFromBottom (6);
        return inner;
    };

    // Row 1: detector + output
    auto row1 = area.removeFromTop (rowH);
    {
        auto r = beginGroup (row1, "DETECTOR", 12 + choiceW + knobW * 6);
        placeChoice (r, ids::detector, &sidechainButton);
        for (auto* id : { &ids::attack, &ids::release, &ids::sens, &ids::thresh, &ids::range, &ids::curve })
            placeKnob (r, *id);
    }
    {
        auto r = beginGroup (row1, "OUTPUT", row1.getWidth());
        placeChoice (r, ids::panLaw, nullptr);
        placeKnob (r, ids::mix);
        placeKnob (r, ids::output);
    }

    area.removeFromTop (gap);

    // Row 2: motion + paths
    auto row2 = area.removeFromTop (rowH);
    {
        auto r = beginGroup (row2, "MOTION", 12 + choiceW + knobW * 3);
        placeChoice (r, ids::motion, &invertButton);
        placeKnob (r, ids::rate);
        placeKnob (r, ids::transient);
        placeKnob (r, ids::glide);
    }
    {
        auto r = beginGroup (row2, "PATHS  (quiet = start, loud = end)", row2.getWidth());
        for (auto* id : { &ids::startL, &ids::endL, &ids::startR, &ids::endR })
            placeKnob (r, *id);
    }
}

juce::AudioProcessorEditor* KineticPannerProcessor::createEditor()
{
    return new KineticPannerEditor (*this);
}
