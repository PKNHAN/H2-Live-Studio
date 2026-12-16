#pragma once

#include <JuceHeader.h>
#include "VoiceChain.h"
#include "PluginRack.h"
#include "MusicPlayer.h"
#include "SfxBank.h"
#include "Recorder.h"
#include "LoopbackCapture.h"
#include "KeyDetector.h"

struct MixParams
{
    std::atomic<bool> micOn { true };
    std::atomic<int> micChannel { 0 };      // which input of the card the mic is on (0 = Mic 1)
    std::atomic<int> outputPair { 0 };      // which output pair to use (0 = outputs 1/2)
    std::atomic<float> musicGainDb { -6.0f };
    std::atomic<float> sfxGainDb { -6.0f };
    std::atomic<float> masterGainDb { 0.0f };
    std::atomic<bool> limiterOn { true };
};

// Owns the audio device (ASIO preferred) and mixes voice + music + sound effects.
class AudioEngine : private juce::AudioIODeviceCallback
{
public:
    AudioEngine();
    ~AudioEngine() override;

    void initialise (const juce::XmlElement* savedDeviceState);

    juce::AudioDeviceManager& getDeviceManager() { return deviceManager; }
    VoiceParams& getVoiceParams() { return voiceParams; }
    MixParams& getMixParams() { return mix; }
    PluginRack& getPluginRack() { return rack; }
    MusicPlayer& getMusic() { return music; }
    SfxBank& getSfx() { return sfx; }
    Recorder& getRecorder() { return recorder; }
    LoopbackCapture& getLoopback() { return loopback; }
    KeyDetector& getKeyDetector() { return keyDetector; }

    double getSampleRate() const { return currentRate.load(); }
    int getBlockSize() const { return currentBlock.load(); }
    double getLatencyMs() const;   // input + output + plugins, as reported by the driver
    float getMicLevel() const { return micLevel.load(); }
    float getOutLevelL() const { return outL.load(); }
    float getOutLevelR() const { return outR.load(); }
    float getVoiceGainReductionDb() const { return voice.getGainReductionDb(); }
    bool wasClipping() { return clipped.exchange (false); }
    int getInputChannelCount() const { return numIns.load(); }
    int getOutputChannelCount() const { return numOuts.load(); }

    bool startRecording();
    void stopRecording();

private:
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                           float* const* outputChannelData, int numOutputChannels,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;

    juce::AudioDeviceManager deviceManager;

    VoiceParams voiceParams;
    MixParams mix;
    PluginRack rack;
    VoiceChain voice { voiceParams, rack };
    MusicPlayer music;
    SfxBank sfx;
    Recorder recorder;
    LoopbackCapture loopback;
    KeyDetector keyDetector;

    juce::AudioBuffer<float> micMono, voiceBuf, musicBuf, sfxBuf, mixBuf;
    juce::dsp::Limiter<float> limiter;
    juce::SmoothedValue<float> musicGain, sfxGain, masterGain, micGate;

    std::atomic<double> currentRate { 48000.0 };
    std::atomic<int> currentBlock { 256 };
    std::atomic<int> numIns { 0 }, numOuts { 0 };
    std::atomic<float> micLevel { 0 }, outL { 0 }, outR { 0 };
    std::atomic<bool> clipped { false };
};
