#pragma once

#include <JuceHeader.h>

// Sound-effect pads (applause, laugh, horn...). The user assigns their own audio files.
class SfxBank
{
public:
    static constexpr int numPads = 6;

    SfxBank();

    void prepare (double sampleRate);
    void render (juce::AudioBuffer<float>& dest, int numSamples); // audio thread, overwrites dest

    bool assign (int pad, const juce::File&);   // message thread
    void clear (int pad);
    void trigger (int pad);                     // any thread
    void stopAll();

    juce::String getPadName (int pad) const;
    juce::File getPadFile (int pad) const;
    void setPadLabel (int pad, const juce::String&);

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    struct Pad
    {
        juce::File file;
        juce::String label;
        juce::AudioBuffer<float> original;   // as decoded
        double originalRate = 44100.0;
        juce::AudioBuffer<float> ready;      // resampled to the device rate
    };

    void resample (Pad&);

    juce::AudioFormatManager formats;
    std::array<Pad, numPads> pads;
    double sr = 48000.0;

    struct Voice { int pad = -1; int pos = 0; };
    std::array<Voice, 8> voices;

    std::atomic<juce::uint32> pendingTriggers { 0 };
    std::atomic<bool> pendingStop { false };
    juce::SpinLock lock;
};
