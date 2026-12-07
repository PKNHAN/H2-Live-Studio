#include "VoiceChain.h"

namespace
{
    const juce::Identifier idVoice ("Voice");

    struct ParamRef { const char* id; std::atomic<float> VoiceParams::* member; };

    const ParamRef floatParams[] = {
        { "inputGainDb",     &VoiceParams::inputGainDb },
        { "gateThresholdDb", &VoiceParams::gateThresholdDb },
        { "lowCutHz",        &VoiceParams::lowCutHz },
        { "lowDb",           &VoiceParams::lowDb },
        { "midDb",           &VoiceParams::midDb },
        { "highDb",          &VoiceParams::highDb },
        { "compAmount",      &VoiceParams::compAmount },
        { "reverbAmount",    &VoiceParams::reverbAmount },
        { "reverbSize",      &VoiceParams::reverbSize },
        { "echoAmount",      &VoiceParams::echoAmount },
        { "echoTimeMs",      &VoiceParams::echoTimeMs },
        { "echoFeedback",    &VoiceParams::echoFeedback },
        { "voiceGainDb",     &VoiceParams::voiceGainDb },
    };
}

juce::ValueTree VoiceParams::toValueTree() const
{
    juce::ValueTree v (idVoice);
    for (auto& p : floatParams)
        v.setProperty (p.id, (this->*(p.member)).load(), nullptr);
    v.setProperty ("fxOn", fxOn.load(), nullptr);
    v.setProperty ("pluginsOn", pluginsOn.load(), nullptr);
    return v;
}

void VoiceParams::fromValueTree (const juce::ValueTree& v)
{
    if (! v.hasType (idVoice))
        return;
    for (auto& p : floatParams)
        if (v.hasProperty (p.id))
            (this->*(p.member)).store ((float) v[p.id]);
    fxOn.store ((bool) v.getProperty ("fxOn", true));
    pluginsOn.store ((bool) v.getProperty ("pluginsOn", true));
}

//==============================================================================
VoiceChain::VoiceChain (VoiceParams& p, PluginRack& r) : params (p), rack (r) {}

void VoiceChain::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = maxBlockSize;

    juce::dsp::ProcessSpec mono { sr, (juce::uint32) maxBlock, 1 };
    juce::dsp::ProcessSpec stereo { sr, (juce::uint32) maxBlock, 2 };

    for (auto* f : { &lowCut, &lowShelf, &midPeak, &highShelf })
    {
        f->coefficients = new juce::dsp::IIR::Coefficients<float> (1, 0, 1, 0);
        f->prepare (mono);
    }
    lastLowCut = lastLow = lastMid = lastHigh = -1000.0f;
    updateFilters();

    gate.prepare (mono);
    gate.setRatio (8.0f);
    gate.setAttack (1.0f);
    gate.setRelease (180.0f);

    comp.prepare (mono);
    comp.setAttack (6.0f);
    comp.setRelease (140.0f);

    reverb.prepare (stereo);
    lastReverbSize = -1.0f;

    wetBuffer.setSize (2, maxBlock, false, true, false);
    echoLine.setSize (2, (int) (sr * 2.0) + 4, false, true, false);
    echoLine.clear();
    echoWritePos = 0;

    for (auto* s : { &inputGain, &outputGain, &reverbWet, &echoWet })
        s->reset (sr, 0.03);
    echoDelaySamples.reset (sr, 0.25);
    echoDelaySamples.setCurrentAndTargetValue ((float) (params.echoTimeMs.load() * 0.001 * sr));

    reset();
}

void VoiceChain::reset()
{
    for (auto* f : { &lowCut, &lowShelf, &midPeak, &highShelf })
        f->reset();
    gate.reset();
    comp.reset();
    reverb.reset();
    echoLine.clear();
}

void VoiceChain::updateFilters()
{
    using AC = juce::dsp::IIR::ArrayCoefficients<float>;

    const float lc = juce::jlimit (20.0f, 400.0f, params.lowCutHz.load());
    const float lo = params.lowDb.load();
    const float mi = params.midDb.load();
    const float hi = params.highDb.load();

    if (lc != lastLowCut)  { *lowCut.coefficients    = AC::makeHighPass (sr, lc, 0.707f); lastLowCut = lc; }
    if (lo != lastLow)     { *lowShelf.coefficients  = AC::makeLowShelf (sr, 120.0f, 0.7f, juce::Decibels::decibelsToGain (lo)); lastLow = lo; }
    if (mi != lastMid)     { *midPeak.coefficients   = AC::makePeakFilter (sr, 2500.0f, 0.9f, juce::Decibels::decibelsToGain (mi)); lastMid = mi; }
    if (hi != lastHigh)    { *highShelf.coefficients = AC::makeHighShelf (sr, 9000.0f, 0.7f, juce::Decibels::decibelsToGain (hi)); lastHigh = hi; }
}

void VoiceChain::process (float* mono, juce::AudioBuffer<float>& out, int numSamples)
{
    jassert (numSamples <= maxBlock);
    updateFilters();

    // 1. input trim
    inputGain.setTargetValue (juce::Decibels::decibelsToGain (params.inputGainDb.load()));
    for (int i = 0; i < numSamples; ++i)
        mono[i] *= inputGain.getNextValue();

    float* chans[] = { mono };
    juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // 2. high-pass, 3. gate
    lowCut.process (ctx);

    const float gateDb = params.gateThresholdDb.load();
    if (gateDb > -79.0f)
    {
        gate.setThreshold (gateDb);
        gate.process (ctx);
    }

    // 4. tone
    lowShelf.process (ctx);
    midPeak.process (ctx);
    highShelf.process (ctx);

    // 5. compressor: one "amount" knob drives threshold, ratio and make-up gain
    const float amount = juce::jlimit (0.0f, 100.0f, params.compAmount.load()) / 100.0f;
    if (amount > 0.001f)
    {
        const float threshold = -32.0f * amount;
        const float ratio = 1.5f + 4.5f * amount;
        comp.setThreshold (threshold);
        comp.setRatio (ratio);

        float before = 0.0f;
        for (int i = 0; i < numSamples; ++i) before += mono[i] * mono[i];

        comp.process (ctx);

        float after = 0.0f;
        for (int i = 0; i < numSamples; ++i) after += mono[i] * mono[i];
        if (before > 1.0e-9f)
            gainReductionDb.store (juce::jmin (0.0f, 10.0f * std::log10 ((after + 1.0e-12f) / before)));

        const float makeup = juce::Decibels::decibelsToGain (-threshold * (1.0f - 1.0f / ratio) * 0.5f);
        juce::FloatVectorOperations::multiply (mono, makeup, numSamples);
    }
    else
    {
        gainReductionDb.store (0.0f);
    }

    // mono -> stereo for the plugin rack (most vocal plugins expect stereo)
    out.copyFrom (0, 0, mono, numSamples);
    out.copyFrom (1, 0, mono, numSamples);

    // 6. plugins (auto-tune ...)
    if (params.pluginsOn.load())
        rack.process (out, numSamples);

    // 7. reverb + echo, mixed in parallel on top of the dry voice
    const bool fx = params.fxOn.load();
    reverbWet.setTargetValue (fx ? params.reverbAmount.load() / 100.0f : 0.0f);
    echoWet.setTargetValue (fx ? params.echoAmount.load() / 100.0f : 0.0f);

    const float size = params.reverbSize.load();
    if (size != lastReverbSize)
    {
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = juce::jlimit (0.0f, 1.0f, size / 100.0f);
        rp.damping = 0.45f;
        rp.wetLevel = 1.0f;
        rp.dryLevel = 0.0f;
        rp.width = 1.0f;
        reverb.setParameters (rp);
        lastReverbSize = size;
    }

    if (reverbWet.isSmoothing() || reverbWet.getTargetValue() > 0.0f)
    {
        for (int ch = 0; ch < 2; ++ch)
            wetBuffer.copyFrom (ch, 0, out, ch, 0, numSamples);

        juce::dsp::AudioBlock<float> wetBlock (wetBuffer.getArrayOfWritePointers(), 2, (size_t) numSamples);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (wetBlock));

        auto* l = out.getWritePointer (0);
        auto* r = out.getWritePointer (1);
        auto* wl = wetBuffer.getReadPointer (0);
        auto* wr = wetBuffer.getReadPointer (1);
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = reverbWet.getNextValue() * 0.6f;
            l[i] += wl[i] * g;
            r[i] += wr[i] * g;
        }
    }
    else
    {
        reverbWet.skip (numSamples);
    }

    // simple stereo echo with a soft (low-passed) feedback path
    {
        const int lineLen = echoLine.getNumSamples();
        echoDelaySamples.setTargetValue ((float) (juce::jlimit (60.0f, 800.0f, params.echoTimeMs.load()) * 0.001 * sr));
        const float fb = juce::jlimit (0.0f, 0.9f, params.echoFeedback.load() / 100.0f);

        auto* l = out.getWritePointer (0);
        auto* r = out.getWritePointer (1);
        auto* el = echoLine.getWritePointer (0);
        auto* er = echoLine.getWritePointer (1);

        float& lpL = echoLpL;
        float& lpR = echoLpR;

        for (int i = 0; i < numSamples; ++i)
        {
            const float d = echoDelaySamples.getNextValue();
            float readPos = (float) echoWritePos - d;
            while (readPos < 0.0f) readPos += (float) lineLen;
            const int i0 = (int) readPos;
            const int i1 = (i0 + 1) % lineLen;
            const float frac = readPos - (float) i0;

            const float dl = el[i0] + (el[i1] - el[i0]) * frac;
            const float dr = er[i0] + (er[i1] - er[i0]) * frac;

            lpL += 0.35f * (dl - lpL);
            lpR += 0.35f * (dr - lpR);

            el[echoWritePos] = l[i] + lpR * fb;  // slight ping-pong
            er[echoWritePos] = r[i] + lpL * fb;
            echoWritePos = (echoWritePos + 1) % lineLen;

            const float g = echoWet.getNextValue() * 0.55f;
            l[i] += dl * g;
            r[i] += dr * g;
        }
    }

    // 8. voice level
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (params.voiceGainDb.load()));
    outputGain.applyGain (out, numSamples);
}
