#pragma once

#include <JuceHeader.h>
#include "PluginRack.h"

// Settings for the built-in voice processing, shared between the UI (message thread)
// and the audio thread. Every field is atomic so the UI can write at any time.
struct VoiceParams
{
    std::atomic<float> inputGainDb { 0.0f };    // trim before anything else
    std::atomic<float> gateThresholdDb { -55.0f }; // noise gate, -80 = off
    std::atomic<float> lowCutHz { 90.0f };      // high-pass to remove rumble/pops
    std::atomic<float> lowDb { 0.0f };          // low shelf 120 Hz
    std::atomic<float> midDb { 0.0f };          // peak 2.5 kHz
    std::atomic<float> highDb { 0.0f };         // high shelf 9 kHz
    std::atomic<float> compAmount { 40.0f };    // 0..100, maps to threshold/ratio
    std::atomic<float> reverbAmount { 30.0f };  // 0..100 wet
    std::atomic<float> reverbSize { 55.0f };    // 0..100 room size
    std::atomic<float> echoAmount { 15.0f };    // 0..100 wet
    std::atomic<float> echoTimeMs { 260.0f };   // 60..800
    std::atomic<float> echoFeedback { 35.0f };  // 0..90
    std::atomic<float> voiceGainDb { 0.0f };    // level of the voice into the mix

    std::atomic<bool> fxOn { true };       // "Vang": reverb + echo
    std::atomic<bool> pluginsOn { true };  // "Tune": plugin rack (auto-tune etc.)

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);
};

// Mono mic in -> stereo processed voice out.
// Order: trim -> high-pass -> gate -> EQ -> compressor -> plugin rack -> reverb/echo -> gain.
class VoiceChain
{
public:
    VoiceChain (VoiceParams&, PluginRack&);

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    // mono: numSamples of mic signal (modified in place).
    // out: 2-channel buffer that receives the processed stereo voice.
    void process (float* mono, juce::AudioBuffer<float>& out, int numSamples);

    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

private:
    void updateFilters();

    VoiceParams& params;
    PluginRack& rack;

    double sr = 48000.0;
    int maxBlock = 512;

    using IIR = juce::dsp::IIR::Filter<float>;
    IIR lowCut, lowShelf, midPeak, highShelf;
    float lastLowCut = -1, lastLow = -100, lastMid = -100, lastHigh = -100;

    juce::dsp::NoiseGate<float> gate;
    juce::dsp::Compressor<float> comp;
    juce::dsp::Reverb reverb;
    float lastReverbSize = -1;

    juce::AudioBuffer<float> wetBuffer;
    juce::AudioBuffer<float> echoLine;
    int echoWritePos = 0;
    float echoLpL = 0.0f, echoLpR = 0.0f;
    juce::SmoothedValue<float> echoDelaySamples;

    juce::SmoothedValue<float> inputGain, outputGain, reverbWet, echoWet;
    std::atomic<float> gainReductionDb { 0.0f };
};
