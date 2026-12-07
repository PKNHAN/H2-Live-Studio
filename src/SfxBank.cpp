#include "SfxBank.h"

SfxBank::SfxBank()
{
    formats.registerBasicFormats();
}

void SfxBank::resample (Pad& p)
{
    if (p.original.getNumSamples() == 0)
    {
        p.ready.setSize (2, 0);
        return;
    }

    const double ratio = p.originalRate / sr;
    const int outLen = (int) std::ceil (p.original.getNumSamples() / ratio);
    p.ready.setSize (2, outLen, false, true, false);

    for (int ch = 0; ch < 2; ++ch)
    {
        const int srcCh = juce::jmin (ch, p.original.getNumChannels() - 1);
        juce::LagrangeInterpolator interp;
        interp.process (ratio, p.original.getReadPointer (srcCh), p.ready.getWritePointer (ch), outLen,
                        p.original.getNumSamples(), 0);
    }
}

void SfxBank::prepare (double sampleRate)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    sr = sampleRate;
    for (auto& p : pads)
        resample (p);
    for (auto& v : voices)
        v = {};
}

bool SfxBank::assign (int pad, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (pad, numPads))
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return false;

    // cap at 30 s: these are short effects
    const auto len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
    Pad fresh;
    fresh.file = file;
    fresh.label = file.getFileNameWithoutExtension();
    fresh.originalRate = reader->sampleRate;
    fresh.original.setSize ((int) juce::jlimit (1u, 2u, reader->numChannels), len);
    reader->read (&fresh.original, 0, len, 0, true, true);

    const juce::SpinLock::ScopedLockType sl (lock);
    fresh.label = pads[(size_t) pad].label.isNotEmpty() && pads[(size_t) pad].file == file ? pads[(size_t) pad].label : fresh.label;
    pads[(size_t) pad].file = fresh.file;
    pads[(size_t) pad].label = fresh.label;
    pads[(size_t) pad].originalRate = fresh.originalRate;
    pads[(size_t) pad].original = std::move (fresh.original);
    resample (pads[(size_t) pad]);
    for (auto& v : voices)
        if (v.pad == pad) v = {};
    return true;
}

void SfxBank::clear (int pad)
{
    if (! juce::isPositiveAndBelow (pad, numPads))
        return;
    const juce::SpinLock::ScopedLockType sl (lock);
    pads[(size_t) pad] = Pad();
    for (auto& v : voices)
        if (v.pad == pad) v = {};
}

void SfxBank::trigger (int pad)
{
    if (juce::isPositiveAndBelow (pad, numPads))
        pendingTriggers.fetch_or (1u << pad);
}

void SfxBank::stopAll() { pendingStop = true; }

juce::String SfxBank::getPadName (int pad) const
{
    return juce::isPositiveAndBelow (pad, numPads) ? pads[(size_t) pad].label : juce::String();
}

juce::File SfxBank::getPadFile (int pad) const
{
    return juce::isPositiveAndBelow (pad, numPads) ? pads[(size_t) pad].file : juce::File();
}

void SfxBank::setPadLabel (int pad, const juce::String& s)
{
    if (juce::isPositiveAndBelow (pad, numPads))
        pads[(size_t) pad].label = s;
}

void SfxBank::render (juce::AudioBuffer<float>& dest, int numSamples)
{
    dest.clear (0, numSamples);

    const juce::SpinLock::ScopedTryLockType tl (lock);
    if (! tl.isLocked())
        return;

    if (pendingStop.exchange (false))
        for (auto& v : voices) v = {};

    const auto triggers = pendingTriggers.exchange (0);
    for (int pad = 0; pad < numPads; ++pad)
    {
        if ((triggers & (1u << pad)) == 0 || pads[(size_t) pad].ready.getNumSamples() == 0)
            continue;

        // re-trigger restarts the same pad instead of stacking it
        Voice* slot = nullptr;
        for (auto& v : voices) if (v.pad == pad) { slot = &v; break; }
        if (slot == nullptr)
            for (auto& v : voices) if (v.pad < 0) { slot = &v; break; }
        if (slot == nullptr)
            slot = &voices[0];
        *slot = { pad, 0 };
    }

    for (auto& v : voices)
    {
        if (v.pad < 0)
            continue;
        auto& buf = pads[(size_t) v.pad].ready;
        const int n = juce::jmin (numSamples, buf.getNumSamples() - v.pos);
        if (n <= 0) { v = {}; continue; }
        for (int ch = 0; ch < 2; ++ch)
            dest.addFrom (ch, 0, buf, ch, v.pos, n);
        v.pos += n;
        if (v.pos >= buf.getNumSamples())
            v = {};
    }
}

juce::ValueTree SfxBank::toValueTree() const
{
    juce::ValueTree v ("Sfx");
    for (int i = 0; i < numPads; ++i)
    {
        juce::ValueTree p ("Pad");
        p.setProperty ("index", i, nullptr);
        p.setProperty ("file", pads[(size_t) i].file.getFullPathName(), nullptr);
        p.setProperty ("label", pads[(size_t) i].label, nullptr);
        v.appendChild (p, nullptr);
    }
    return v;
}

void SfxBank::fromValueTree (const juce::ValueTree& v)
{
    for (auto p : v)
    {
        const int i = p["index"];
        const juce::File f (p["file"].toString());
        if (f.existsAsFile() && assign (i, f))
            setPadLabel (i, p["label"].toString());
    }
}
