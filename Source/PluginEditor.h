#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"

class KrawallEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KrawallEditor (KrawallProcessor&);
    ~KrawallEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    struct Section
    {
        juce::String title;
        juce::Colour accent;
        juce::Rectangle<int> bounds, titleArea;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const juce::ParameterID&, const juce::String& name, juce::Colour);
    void setupToggle (juce::ToggleButton&, std::unique_ptr<ButtonAtt>&, const juce::ParameterID&, const juce::String&, juce::Colour);
    void setupCombo (juce::ComboBox&, std::unique_ptr<ComboAtt>&, const juce::ParameterID&, juce::Colour);
    void layoutSection (Section&, juce::ToggleButton* power,
                        std::initializer_list<juce::Component*> controls,
                        std::initializer_list<Knob*> knobs);

    KrawallProcessor& proc;
    KrawallLookAndFeel lnf;   // muss vor allen Komponenten deklariert sein

    Section secDrive, secFilter, secEcho, secOut;

    Knob driveAmount, driveTone;
    Knob cutoff, resonance, lfoRate, lfoDivision, lfoDepth;
    Knob echoTime, echoDivision, feedback, echoTone, echoMix;
    Knob output;

    juce::ToggleButton driveOn, filterOn, lfoSync, echoOn, echoSync, pingPong;
    std::unique_ptr<ButtonAtt> driveOnAtt, filterOnAtt, lfoSyncAtt, echoOnAtt, echoSyncAtt, pingPongAtt;

    juce::ComboBox driveMode, filterType, presetBox;
    std::unique_ptr<ComboAtt> driveModeAtt, filterTypeAtt;

    juce::Rectangle<int> lfoLamp;
    float lampValue = 0.0f;
    int lastProgram = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KrawallEditor)
};
