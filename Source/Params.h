#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace ID
{
    inline const juce::ParameterID driveOn      { "driveOn", 1 };
    inline const juce::ParameterID driveAmount  { "driveAmount", 1 };
    inline const juce::ParameterID driveTone    { "driveTone", 1 };
    inline const juce::ParameterID driveMode    { "driveMode", 1 };

    inline const juce::ParameterID filterOn     { "filterOn", 1 };
    inline const juce::ParameterID filterType   { "filterType", 1 };
    inline const juce::ParameterID cutoff       { "cutoff", 1 };
    inline const juce::ParameterID resonance    { "resonance", 1 };
    inline const juce::ParameterID lfoRate      { "lfoRate", 1 };
    inline const juce::ParameterID lfoSync      { "lfoSync", 1 };
    inline const juce::ParameterID lfoDivision  { "lfoDivision", 1 };
    inline const juce::ParameterID lfoDepth     { "lfoDepth", 1 };

    inline const juce::ParameterID echoOn       { "echoOn", 1 };
    inline const juce::ParameterID echoTime     { "echoTime", 1 };
    inline const juce::ParameterID echoSync     { "echoSync", 1 };
    inline const juce::ParameterID echoDivision { "echoDivision", 1 };
    inline const juce::ParameterID feedback     { "feedback", 1 };
    inline const juce::ParameterID echoTone     { "echoTone", 1 };
    inline const juce::ParameterID echoMix      { "echoMix", 1 };
    inline const juce::ParameterID pingPong     { "pingPong", 1 };

    inline const juce::ParameterID output       { "output", 1 };
}

// Notenwerte, sortiert von lang nach kurz (angenehm am Drehregler)
inline juce::StringArray divisionNames()
{
    return { "2/1", "1/1", "1/2.", "1/2", "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/8T", "1/16", "1/16T" };
}

inline double divisionBeats (int index)
{
    static constexpr double beats[] { 8.0, 4.0, 3.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0 };
    return beats[juce::jlimit (0, 11, index)];
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using Fmt = std::function<String (float, int)>;

    const Fmt pct  = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const Fmt hz   = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz"
                                                             : String (roundToInt (v)) + " Hz"; };
    const Fmt rate = [] (float v, int) { return String (v, v < 1.0f ? 2 : 1) + " Hz"; };
    const Fmt ms   = [] (float v, int) { return String (roundToInt (v)) + " ms"; };
    const Fmt db   = [] (float v, int) { return String (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };

    auto range = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        return r;
    };

    auto fl = [] (const ParameterID& id, const String& name, NormalisableRange<float> r, float def, Fmt f)
    {
        return std::make_unique<AudioParameterFloat> (id, name, r, def,
                   AudioParameterFloatAttributes().withStringFromValueFunction (std::move (f)));
    };

    AudioProcessorValueTreeState::ParameterLayout layout;

    // Drive
    layout.add (std::make_unique<AudioParameterBool> (ID::driveOn, "Drive On", true));
    layout.add (fl (ID::driveAmount, "Drive", range (0.0f, 100.0f, 0.0f), 35.0f, pct));
    layout.add (fl (ID::driveTone, "Drive Tone", range (0.0f, 100.0f, 0.0f), 60.0f, pct));
    layout.add (std::make_unique<AudioParameterChoice> (ID::driveMode, "Drive Mode",
                                                        StringArray { "Warm", "Crunch", "Fuzz" }, 0));
    // Auto-Filter
    layout.add (std::make_unique<AudioParameterBool> (ID::filterOn, "Filter On", true));
    layout.add (std::make_unique<AudioParameterChoice> (ID::filterType, "Filter Type",
                                                        StringArray { "Lowpass", "Bandpass", "Highpass" }, 0));
    layout.add (fl (ID::cutoff, "Cutoff", range (20.0f, 20000.0f, 1000.0f), 1200.0f, hz));
    layout.add (fl (ID::resonance, "Resonance", range (0.0f, 100.0f, 0.0f), 30.0f, pct));
    layout.add (fl (ID::lfoRate, "LFO Rate", range (0.05f, 10.0f, 1.0f), 1.0f, rate));
    layout.add (std::make_unique<AudioParameterBool> (ID::lfoSync, "LFO Sync", false));
    layout.add (std::make_unique<AudioParameterChoice> (ID::lfoDivision, "LFO Division", divisionNames(), 5));
    layout.add (fl (ID::lfoDepth, "LFO Depth", range (0.0f, 100.0f, 0.0f), 50.0f, pct));
    // Echo
    layout.add (std::make_unique<AudioParameterBool> (ID::echoOn, "Echo On", true));
    layout.add (fl (ID::echoTime, "Echo Time", range (10.0f, 2000.0f, 400.0f), 375.0f, ms));
    layout.add (std::make_unique<AudioParameterBool> (ID::echoSync, "Echo Sync", false));
    layout.add (std::make_unique<AudioParameterChoice> (ID::echoDivision, "Echo Division", divisionNames(), 6));
    layout.add (fl (ID::feedback, "Feedback", range (0.0f, 110.0f, 0.0f), 40.0f, pct));
    layout.add (fl (ID::echoTone, "Echo Tone", range (0.0f, 100.0f, 0.0f), 50.0f, pct));
    layout.add (fl (ID::echoMix, "Echo Mix", range (0.0f, 100.0f, 0.0f), 30.0f, pct));
    layout.add (std::make_unique<AudioParameterBool> (ID::pingPong, "Ping-Pong", false));
    // Out
    layout.add (fl (ID::output, "Output", range (-24.0f, 12.0f, 0.0f), 0.0f, db));

    return layout;
}
