#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
struct PresetValue { const char* id; float value; };
struct Preset      { const char* name; std::vector<PresetValue> values; };

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list
    {
        { "Init", {} },
        { "Wah Crunch",  { { "driveMode", 1 }, { "driveAmount", 55 }, { "filterType", 1 }, { "cutoff", 900 },
                           { "resonance", 65 }, { "lfoSync", 1 }, { "lfoDivision", 8 }, { "lfoDepth", 70 }, { "echoOn", 0 } } },
        { "Dub Space",   { { "driveAmount", 15 }, { "cutoff", 2500 }, { "resonance", 20 }, { "lfoRate", 0.15f },
                           { "lfoDepth", 40 }, { "echoSync", 1 }, { "echoDivision", 4 }, { "feedback", 75 },
                           { "echoTone", 35 }, { "echoMix", 40 }, { "pingPong", 1 } } },
        { "Fuzz Sweep",  { { "driveMode", 2 }, { "driveAmount", 70 }, { "driveTone", 45 }, { "cutoff", 600 },
                           { "resonance", 55 }, { "lfoRate", 0.4f }, { "lfoDepth", 85 }, { "feedback", 30 }, { "echoMix", 20 } } },
        { "Lo-Fi Ping",  { { "driveAmount", 30 }, { "driveTone", 25 }, { "filterType", 2 }, { "cutoff", 400 },
                           { "resonance", 10 }, { "lfoRate", 0.2f }, { "lfoDepth", 20 }, { "echoTime", 250 },
                           { "feedback", 60 }, { "echoTone", 20 }, { "echoMix", 45 }, { "pingPong", 1 } } },
        { "Space Oscillator", { { "driveAmount", 40 }, { "lfoDepth", 30 }, { "echoTime", 420 },
                                { "feedback", 105 }, { "echoTone", 55 }, { "echoMix", 50 } } },
        { "Clean Echo",  { { "driveOn", 0 }, { "filterOn", 0 }, { "echoSync", 1 }, { "echoDivision", 6 },
                           { "feedback", 35 }, { "echoMix", 30 } } },
    };
    return list;
}
} // namespace

KrawallProcessor::KrawallProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KRAWALL", createParameterLayout())
{
    auto get = [this] (const juce::ParameterID& id) { return apvts.getRawParameterValue (id.getParamID()); };
    p.driveOn = get (ID::driveOn);       p.driveAmount = get (ID::driveAmount);
    p.driveTone = get (ID::driveTone);   p.driveMode = get (ID::driveMode);
    p.filterOn = get (ID::filterOn);     p.filterType = get (ID::filterType);
    p.cutoff = get (ID::cutoff);         p.resonance = get (ID::resonance);
    p.lfoRate = get (ID::lfoRate);       p.lfoSync = get (ID::lfoSync);
    p.lfoDivision = get (ID::lfoDivision); p.lfoDepth = get (ID::lfoDepth);
    p.echoOn = get (ID::echoOn);         p.echoTime = get (ID::echoTime);
    p.echoSync = get (ID::echoSync);     p.echoDivision = get (ID::echoDivision);
    p.feedback = get (ID::feedback);     p.echoTone = get (ID::echoTone);
    p.echoMix = get (ID::echoMix);       p.pingPong = get (ID::pingPong);
    p.output = get (ID::output);
}

bool KrawallProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void KrawallProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);

    oversampler.reset();
    oversampler.initProcessing ((size_t) maxBlock);
    const int latency = (int) std::lround (oversampler.getLatencyInSamples());
    setLatencySamples (latency);
    for (auto& d : dryDelay) d.setDelay (latency);

    monoBuffer.setSize (1, maxBlock);
    dryBuffer.setSize (2, maxBlock);

    driveGain.reset (sr * 2.0, 0.03);   // läuft im 2x-Oversampling
    driveMakeup.reset (sr, 0.03);
    driveWet.reset (sr, 0.02);
    cutoffSm.reset (sr, 0.03);
    qSm.reset (sr, 0.03);
    depthSm.reset (sr, 0.05);
    filterWet.reset (sr, 0.02);
    echoIn.reset (sr, 0.02);
    feedbackSm.reset (sr, 0.05);
    echoDry.reset (sr, 0.03);
    echoWet.reset (sr, 0.03);
    outSm.reset (sr, 0.03);

    for (auto& f : toneLP)  f.reset();
    for (auto& f : dcBlock) f.reset();
    for (auto& f : svf)     f.reset();
    for (auto& f : echoLP)  f.reset();
    for (auto& f : echoHP)  f.reset();
    for (auto& d : delay)   d.prepare ((int) (4.2 * sr));

    delayGlide = 1.0 - std::exp (-1.0 / (0.12 * sr));   // ~120 ms Tape-Glide
    lfoPhase = 0.0;

    updateParameters (true);
    delaySmoothed = blk.delayTarget;
}

void KrawallProcessor::updateParameters (bool snap)
{
    auto set = [snap] (auto& sm, float v) { if (snap) sm.setCurrentAndTargetValue (v); else sm.setTargetValue (v); };
    auto on  = [] (std::atomic<float>* a) { return a->load() > 0.5f; };

    // Drive: 0..40 dB Gain, Auto-Gain kompensiert ~30 %
    const float driveDb = p.driveAmount->load() * 0.4f;
    set (driveGain,   juce::Decibels::decibelsToGain (driveDb));
    set (driveMakeup, juce::Decibels::decibelsToGain (-0.3f * driveDb));
    set (driveWet,    on (p.driveOn) ? 1.0f : 0.0f);
    blk.driveMode = (int) p.driveMode->load();
    const float toneHz = 800.0f * std::pow (22.5f, p.driveTone->load() * 0.01f);   // 800 Hz .. 18 kHz
    for (auto& f : toneLP) f.setCutoff (toneHz, (float) sr);

    // Filter
    set (filterWet, on (p.filterOn) ? 1.0f : 0.0f);
    set (cutoffSm,  p.cutoff->load());
    set (qSm,       0.6f * std::pow (25.0f, p.resonance->load() * 0.01f));          // Q 0.6 .. 15
    set (depthSm,   p.lfoDepth->load() * 0.01f);
    blk.filterType = (int) p.filterType->load();
    blk.lfoSync    = on (p.lfoSync);
    blk.lfoBeats   = divisionBeats ((int) p.lfoDivision->load());
    blk.lfoHz      = blk.lfoSync ? hostBpm / 60.0 / blk.lfoBeats : (double) p.lfoRate->load();

    // Echo
    set (echoIn,     on (p.echoOn) ? 1.0f : 0.0f);
    set (feedbackSm, p.feedback->load() * 0.01f);
    const float mix = p.echoMix->load() * 0.01f;
    set (echoDry, std::min (1.0f, 2.0f * (1.0f - mix)));
    set (echoWet, std::min (1.0f, 2.0f * mix));
    const float echoToneHz = 1200.0f * std::pow (15.0f, p.echoTone->load() * 0.01f);
    for (auto& f : echoLP) f.setCutoff (echoToneHz, (float) sr);
    for (auto& f : echoHP) f.setCutoff (90.0f, (float) sr);
    double ms = on (p.echoSync) ? divisionBeats ((int) p.echoDivision->load()) * 60000.0 / hostBpm
                                : (double) p.echoTime->load();
    ms = juce::jlimit (10.0, 4000.0, ms);
    blk.delayTarget = ms * 0.001 * sr;
    blk.pingPong = on (p.pingPong);

    set (outSm, juce::Decibels::decibelsToGain (p.output->load()));
}

void KrawallProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < numCh; ++ch)
        buffer.clear (ch, 0, n);
    if (numCh == 0 || n == 0) return;

    double ppq = 0.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) hostBpm = juce::jlimit (20.0, 999.0, *bpm);
            if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); }
        }

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    // In Häppchen ≤ maxBlock verarbeiten (manche Hosts liefern größere Blöcke)
    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = std::min (maxBlock, n - start);
        float* l = L + start;
        float* r = R != nullptr ? R + start : monoBuffer.getWritePointer (0);
        if (R == nullptr) std::copy (l, l + len, r);

        const double chunkPpq = ppq + (double) start / sr * hostBpm / 60.0;
        processChunk (l, r, len, chunkPpq, playing);

        if (R == nullptr)
            for (int i = 0; i < len; ++i) l[i] = 0.5f * (l[i] + r[i]);
    }
}

void KrawallProcessor::processChunk (float* L, float* R, int n, double ppq, bool playing)
{
    updateParameters (false);

    // ---------- Dry-Kopie, latenzausgeglichen
    float* dryL = dryBuffer.getWritePointer (0);
    float* dryR = dryBuffer.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        dryL[i] = dryDelay[0].process (L[i]);
        dryR[i] = dryDelay[1].process (R[i]);
    }

    // ---------- DRIVE (2x Oversampling)
    {
        float* chans[] = { L, R };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        auto up = oversampler.processSamplesUp (block);
        float* uL = up.getChannelPointer (0);
        float* uR = up.getChannelPointer (1);
        const int mode = blk.driveMode;
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const float g = driveGain.getNextValue();
            uL[i] = kdsp::shape (uL[i] * g, mode);
            uR[i] = kdsp::shape (uR[i] * g, mode);
        }
        oversampler.processSamplesDown (block);
    }
    for (int i = 0; i < n; ++i)
    {
        const float mk = driveMakeup.getNextValue();
        const float w  = driveWet.getNextValue();
        const float wl = dcBlock[0].process (toneLP[0].process (L[i])) * mk;
        const float wr = dcBlock[1].process (toneLP[1].process (R[i])) * mk;
        L[i] = dryL[i] + w * (wl - dryL[i]);
        R[i] = dryR[i] + w * (wr - dryR[i]);
    }

    // ---------- AUTO-FILTER
    if (blk.lfoSync && playing)
    {
        const double x = ppq / blk.lfoBeats;     // LFO auf das Taktraster einrasten
        lfoPhase = x - std::floor (x);
    }
    const double inc = blk.lfoHz / sr;
    const float maxFc = (float) sr * 0.45f;
    const int ftype = blk.filterType;
    float lfo = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        lfo = (float) std::sin (juce::MathConstants<double>::twoPi * lfoPhase);
        lfoPhase += inc;
        if (lfoPhase >= 1.0) lfoPhase -= 1.0;

        const float fc = juce::jlimit (20.0f, maxFc, cutoffSm.getNextValue() * std::exp2 (depthSm.getNextValue() * 4.0f * lfo));
        svfCoeffs.set (fc, (float) sr, qSm.getNextValue());

        const float w = filterWet.getNextValue();
        const float yl = kdsp::softLimit (svf[0].process (L[i], svfCoeffs, ftype));
        const float yr = kdsp::softLimit (svf[1].process (R[i], svfCoeffs, ftype));
        L[i] += w * (yl - L[i]);
        R[i] += w * (yr - R[i]);
    }
    lfoDisplay.store (lfo, std::memory_order_relaxed);

    // ---------- ECHO + OUTPUT
    const bool ping = blk.pingPong;
    const double target = blk.delayTarget;
    if (delaySmoothed < 0.0) delaySmoothed = target;

    for (int i = 0; i < n; ++i)
    {
        delaySmoothed += delayGlide * (target - delaySmoothed);
        const double d = std::max (4.0, delaySmoothed);

        float tl = echoLP[0].process (delay[0].read (d));
        float tr = echoLP[1].process (delay[1].read (d));
        tl -= echoHP[0].process (tl);   // Hochpass gegen Matsch im Feedback
        tr -= echoHP[1].process (tr);

        const float fb = feedbackSm.getNextValue();
        const float in = echoIn.getNextValue();
        const float xl = L[i], xr = R[i];

        if (ping)
        {
            delay[0].write (kdsp::softLimit (in * 0.5f * (xl + xr) + fb * tr));
            delay[1].write (kdsp::softLimit (fb * tl));
        }
        else
        {
            delay[0].write (kdsp::softLimit (in * xl + fb * tl));
            delay[1].write (kdsp::softLimit (in * xr + fb * tr));
        }

        const float dryGain = 1.0f + in * (echoDry.getNextValue() - 1.0f);   // Echo aus => Dry voll
        const float wetGain = echoWet.getNextValue();                          // Tails klingen aus
        const float out = outSm.getNextValue();
        L[i] = (xl * dryGain + tl * wetGain) * out;
        R[i] = (xr * dryGain + tr * wetGain) * out;
    }
}

int KrawallProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String KrawallProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) list.size()) ? juce::String (list[(size_t) index].name) : juce::String();
}

void KrawallProcessor::setCurrentProgram (int index)
{
    const auto& list = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return;
    currentProgram = index;

    for (auto* param : getParameters())
        param->setValueNotifyingHost (param->getDefaultValue());

    for (const auto& v : list[(size_t) index].values)
        if (auto* rp = apvts.getParameter (v.id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v.value));
}

void KrawallProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KrawallProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* KrawallProcessor::createEditor() { return new KrawallEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KrawallProcessor(); }
