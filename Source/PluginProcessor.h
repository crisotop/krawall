#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include "Params.h"
#include "DSP.h"

class KrawallProcessor : public juce::AudioProcessor
{
public:
    KrawallProcessor();
    ~KrawallProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> lfoDisplay { 0.0f };   // für die LFO-Lampe im UI

private:
    void updateParameters (bool snap);
    void processChunk (float* L, float* R, int n, double ppq, bool playing);

    struct Params
    {
        std::atomic<float>* driveOn = nullptr;   std::atomic<float>* driveAmount = nullptr;
        std::atomic<float>* driveTone = nullptr; std::atomic<float>* driveMode = nullptr;
        std::atomic<float>* filterOn = nullptr;  std::atomic<float>* filterType = nullptr;
        std::atomic<float>* cutoff = nullptr;    std::atomic<float>* resonance = nullptr;
        std::atomic<float>* lfoRate = nullptr;   std::atomic<float>* lfoSync = nullptr;
        std::atomic<float>* lfoDivision = nullptr; std::atomic<float>* lfoDepth = nullptr;
        std::atomic<float>* echoOn = nullptr;    std::atomic<float>* echoTime = nullptr;
        std::atomic<float>* echoSync = nullptr;  std::atomic<float>* echoDivision = nullptr;
        std::atomic<float>* feedback = nullptr;  std::atomic<float>* echoTone = nullptr;
        std::atomic<float>* echoMix = nullptr;   std::atomic<float>* pingPong = nullptr;
        std::atomic<float>* output = nullptr;
    } p;

    struct BlockState
    {
        int driveMode = 0, filterType = 0;
        bool lfoSync = false, pingPong = false;
        double lfoHz = 1.0, lfoBeats = 1.0, delayTarget = 1000.0;
    } blk;

    double sr = 44100.0, hostBpm = 120.0;
    int maxBlock = 512;
    int currentProgram = 0;

    juce::AudioBuffer<float> monoBuffer, dryBuffer;

    // Drive
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::SmoothedValue<float> driveGain, driveMakeup, driveWet;
    kdsp::OnePole toneLP[2];
    kdsp::DCBlocker dcBlock[2];
    kdsp::IntDelay dryDelay[2];

    // Filter
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffSm;
    juce::SmoothedValue<float> qSm, depthSm, filterWet;
    kdsp::SVFCoeffs svfCoeffs;
    kdsp::SVF svf[2];
    double lfoPhase = 0.0;

    // Echo
    kdsp::DelayLine delay[2];
    kdsp::OnePole echoLP[2], echoHP[2];
    double delaySmoothed = -1.0, delayGlide = 0.0;
    juce::SmoothedValue<float> echoIn, feedbackSm, echoDry, echoWet, outSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KrawallProcessor)
};
