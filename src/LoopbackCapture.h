#pragma once

#include <JuceHeader.h>
#include "MusicPlayer.h"

// Captures what Windows plays on a playback device (WASAPI loopback) so that YouTube and other
// apps can be mixed into the ASIO output and key-shifted like a beat file.
//
// Recommended setup: install VB-Audio Virtual Cable, make "CABLE Input" the Windows default
// playback device, and capture it here. Windows sounds then reach the speaker only through
// H2 Live Studio (and its tone control), never twice.
class LoopbackCapture : public LiveAudioSource
{
public:
    LoopbackCapture();
    ~LoopbackCapture() override;

    static bool isSupported();
    static juce::StringArray getPlaybackDeviceNames();

    // Starts capturing from the named playback device (empty = Windows default).
    bool start (const juce::String& deviceName, double targetSampleRate, juce::String& error);
    void stop();
    bool isRunning() const { return running.load(); }
    juce::String getDeviceName() const { return deviceName; }
    float getLevel() const { return level.load(); }

    // LiveAudioSource
    double getSampleRate() const override { return targetRate; }
    int read (float* left, float* right, int numFrames) override;

    // Called from the capture thread (internal).
    void pushCaptured (const float* interleaved, int numFrames, int numChannels, double rate);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    juce::String deviceName;
    double targetRate = 48000.0;
    std::atomic<bool> running { false };
    std::atomic<float> level { 0.0f };

    static constexpr int fifoSize = 1 << 15;
    juce::AbstractFifo fifo { fifoSize };
    juce::AudioBuffer<float> ring { 2, fifoSize };
    juce::AudioBuffer<float> deinterleaved { 2, 8192 }, resampled { 2, 16384 };
    juce::LagrangeInterpolator interpL, interpR;
};
