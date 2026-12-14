#include "PluginEditor.h"

KrawallEditor::KrawallEditor (KrawallProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    const juce::Colour cDrive (0xffff6b35), cFilter (0xff2ec4b6), cEcho (0xff9b5de5), cOut (0xffe8e8ee);
    secDrive  = { "DRIVE", cDrive, {}, {} };
    secFilter = { "AUTO-FILTER", cFilter, {}, {} };
    secEcho   = { "ECHO", cEcho, {}, {} };
    secOut    = { "OUT", cOut, {}, {} };

    setupToggle (driveOn, driveOnAtt, ID::driveOn, "ON", cDrive);
    setupCombo  (driveMode, driveModeAtt, ID::driveMode, cDrive);
    setupKnob   (driveAmount, ID::driveAmount, "DRIVE", cDrive);
    setupKnob   (driveTone, ID::driveTone, "TONE", cDrive);

    setupToggle (filterOn, filterOnAtt, ID::filterOn, "ON", cFilter);
    setupCombo  (filterType, filterTypeAtt, ID::filterType, cFilter);
    setupToggle (lfoSync, lfoSyncAtt, ID::lfoSync, "SYNC", cFilter);
    setupKnob   (cutoff, ID::cutoff, "CUTOFF", cFilter);
    setupKnob   (resonance, ID::resonance, "RESO", cFilter);
    setupKnob   (lfoRate, ID::lfoRate, "RATE", cFilter);
    setupKnob   (lfoDivision, ID::lfoDivision, "RATE", cFilter);
    setupKnob   (lfoDepth, ID::lfoDepth, "DEPTH", cFilter);

    setupToggle (echoOn, echoOnAtt, ID::echoOn, "ON", cEcho);
    setupToggle (echoSync, echoSyncAtt, ID::echoSync, "SYNC", cEcho);
    setupToggle (pingPong, pingPongAtt, ID::pingPong, "PING-PONG", cEcho);
    setupKnob   (echoTime, ID::echoTime, "TIME", cEcho);
    setupKnob   (echoDivision, ID::echoDivision, "TIME", cEcho);
    setupKnob   (feedback, ID::feedback, "FEEDBACK", cEcho);
    setupKnob   (echoTone, ID::echoTone, "TONE", cEcho);
    setupKnob   (echoMix, ID::echoMix, "MIX", cEcho);

    setupKnob   (output, ID::output, "LEVEL", cOut);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4a4b5a));
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getCurrentProgram())
        {
            proc.setCurrentProgram (idx);
            lastProgram = idx;
        }
    };
    addAndMakeVisible (presetBox);

    setSize (1034, 300);
    timerCallback();
    startTimerHz (30);
}

KrawallEditor::~KrawallEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void KrawallEditor::setupKnob (Knob& k, const juce::ParameterID& id, const juce::String& name, juce::Colour accent)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (k.slider);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (krawallFont (12.0f, true));
    k.label.setColour (juce::Label::textColourId, juce::Colour (0xff9a9bb0));
    addAndMakeVisible (k.label);

    k.att = std::make_unique<SliderAtt> (proc.apvts, id.getParamID(), k.slider);
}

void KrawallEditor::setupToggle (juce::ToggleButton& b, std::unique_ptr<ButtonAtt>& att,
                                 const juce::ParameterID& id, const juce::String& text, juce::Colour accent)
{
    b.setButtonText (text);
    b.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAtt> (proc.apvts, id.getParamID(), b);
}

void KrawallEditor::setupCombo (juce::ComboBox& box, std::unique_ptr<ComboAtt>& att,
                                const juce::ParameterID& id, juce::Colour accent)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id.getParamID())))
        box.addItemList (choice->choices, 1);
    box.setJustificationType (juce::Justification::centred);
    box.setColour (juce::ComboBox::outlineColourId, accent.withAlpha (0.6f));
    addAndMakeVisible (box);
    att = std::make_unique<ComboAtt> (proc.apvts, id.getParamID(), box);
}

void KrawallEditor::layoutSection (Section& s, juce::ToggleButton* power,
                                   std::initializer_list<juce::Component*> controls,
                                   std::initializer_list<Knob*> knobs)
{
    auto r = s.bounds.reduced (12, 10);
    auto top = r.removeFromTop (24);
    if (power != nullptr)
        power->setBounds (top.removeFromRight (46));
    s.titleArea = top;

    r.removeFromTop (8);
    auto ctrl = r.removeFromTop (26);
    if (controls.size() > 0)
    {
        const int n = (int) controls.size();
        const int w = (ctrl.getWidth() - (n - 1) * 8) / n;
        for (auto* c : controls)
        {
            c->setBounds (ctrl.removeFromLeft (w));
            ctrl.removeFromLeft (8);
        }
    }

    r.removeFromTop (10);
    const int kw = r.getWidth() / (int) knobs.size();
    for (auto* k : knobs)
    {
        auto cell = r.removeFromLeft (kw);
        k->label.setBounds (cell.removeFromTop (16));
        k->slider.setBounds (cell);
    }
}

void KrawallEditor::resized()
{
    constexpr int cell = 80, pad = 12, gap = 10;
    auto area = getLocalBounds().reduced (14, 0);

    auto header = area.removeFromTop (56);
    presetBox.setBounds (header.removeFromRight (200).withSizeKeepingCentre (200, 26));
    area.removeFromTop (4);
    area.removeFromBottom (14);

    auto take = [&] (int cells)
    {
        auto r = area.removeFromLeft (cells * cell + 2 * pad);
        area.removeFromLeft (gap);
        return r;
    };
    secDrive.bounds  = take (2);
    secFilter.bounds = take (4);
    secEcho.bounds   = take (4);
    secOut.bounds    = take (1);

    layoutSection (secDrive,  &driveOn,  { &driveMode },             { &driveAmount, &driveTone });
    layoutSection (secFilter, &filterOn, { &filterType, &lfoSync },  { &cutoff, &resonance, &lfoRate, &lfoDepth });
    layoutSection (secEcho,   &echoOn,   { &echoSync, &pingPong },   { &echoTime, &feedback, &echoTone, &echoMix });
    layoutSection (secOut,    nullptr,   {},                         { &output });

    // Sync-Regler liegen exakt auf den freien Reglern
    lfoDivision.slider.setBounds (lfoRate.slider.getBounds());
    lfoDivision.label.setBounds (lfoRate.label.getBounds());
    echoDivision.slider.setBounds (echoTime.slider.getBounds());
    echoDivision.label.setBounds (echoTime.label.getBounds());

    lfoLamp = { secFilter.titleArea.getRight() - 14, secFilter.titleArea.getCentreY() - 5, 10, 10 };
}

void KrawallEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15151c));

    auto header = getLocalBounds().removeFromTop (56).reduced (16, 0);
    g.setColour (juce::Colours::white);
    g.setFont (krawallFont (26.0f, true).withExtraKerningFactor (0.1f));
    g.drawText ("KRAWALL", header.removeFromLeft (170), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff7d7e92));
    g.setFont (krawallFont (12.0f));
    g.drawText ("drive  /  auto-filter  /  echo", header.removeFromLeft (260), juce::Justification::centredLeft);
    g.setFont (krawallFont (12.0f, true));
    g.drawText ("PRESET", presetBox.getBounds().translated (-66, 0).withWidth (58), juce::Justification::centredRight);

    for (auto* s : { &secDrive, &secFilter, &secEcho, &secOut })
    {
        const auto b = s->bounds.toFloat();
        g.setColour (juce::Colour (0xff1f202a));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (juce::Colour (0xff2b2c3a));
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (s->accent);
        g.fillRoundedRectangle (b.getX() + 14.0f, b.getY(), b.getWidth() - 28.0f, 3.0f, 1.5f);
        g.setFont (krawallFont (14.0f, true).withExtraKerningFactor (0.06f));
        g.drawText (s->title, s->titleArea, juce::Justification::centredLeft);
    }

    // LFO-Lampe pulsiert mit dem Filter-LFO
    const float glow = 0.5f + 0.5f * lampValue;
    const float alpha = filterOn.getToggleState() ? 0.15f + 0.85f * glow : 0.1f;
    g.setColour (secFilter.accent.withAlpha (alpha));
    g.fillEllipse (lfoLamp.toFloat());
}

void KrawallEditor::timerCallback()
{
    const float v = proc.lfoDisplay.load (std::memory_order_relaxed);
    if (std::abs (v - lampValue) > 0.02f)
    {
        lampValue = v;
        repaint (lfoLamp.expanded (2));
    }

    const bool fs = lfoSync.getToggleState();
    lfoRate.slider.setVisible (! fs);      lfoRate.label.setVisible (! fs);
    lfoDivision.slider.setVisible (fs);    lfoDivision.label.setVisible (fs);

    const bool es = echoSync.getToggleState();
    echoTime.slider.setVisible (! es);     echoTime.label.setVisible (! es);
    echoDivision.slider.setVisible (es);   echoDivision.label.setVisible (es);

    auto dim = [] (bool on, std::initializer_list<juce::Component*> cs)
    {
        for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.35f);
    };
    dim (driveOn.getToggleState(),  { &driveMode, &driveAmount.slider, &driveTone.slider });
    dim (filterOn.getToggleState(), { &filterType, &lfoSync, &cutoff.slider, &resonance.slider,
                                      &lfoRate.slider, &lfoDivision.slider, &lfoDepth.slider });
    dim (echoOn.getToggleState(),   { &echoSync, &pingPong, &echoTime.slider, &echoDivision.slider,
                                      &feedback.slider, &echoTone.slider, &echoMix.slider });

    const int prog = proc.getCurrentProgram();
    if (prog != lastProgram)
    {
        lastProgram = prog;
        presetBox.setSelectedId (prog + 1, juce::dontSendNotification);
    }
}
