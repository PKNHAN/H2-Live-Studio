#pragma once

#include <JuceHeader.h>

namespace RubberBand { class RubberBandStretcher; }

// Something that produces live stereo audio for the music bus (e.g. YouTube captured via loopback).
struct LiveAudioSource
{
    virtual ~LiveAudioSource() = default;
    virtual double getSampleRate() const = 0;
    // Pull up to numFrames frames; returns how many were actually available.
    virtual int read (float* left, float* right, int numFrames) = 0;
};

// Beat / backing-track player. A background thread decodes the file (or pulls a live source),
// resamples to the device rate, shifts the key with Rubber Band and fills a lock-free FIFO.
// The audio thread only copies out of the FIFO, so decoding never causes dropouts.
class MusicPlayer : private juce::Thread
{
public:
    MusicPlayer();
    ~MusicPlayer() override;

    void prepare (double deviceSampleRate);

    // Audio thread: adds nothing, writes numSamples of stereo music into dest (overwrites).
    void render (juce::AudioBuffer<float>& dest, int numSamples);

    // Message thread
    bool load (const juce::File&);
    void play();
    void pause();
    void togglePlay();
    void stop();
    void seek (double seconds);
    void setSemitones (int);
    int getSemitones() const { return semitones.load(); }

    void setLiveSource (LiveAudioSource*); // nullptr = back to file mode
    bool isLiveMode() const { return liveSource.load() != nullptr; }

    bool isPlaying() const { return playing.load(); }
    double getPositionSeconds() const { return positionSec.load(); }
    double getLengthSeconds() const { return lengthSec.load(); }
    juce::File getCurrentFile() const;

    juce::AudioFormatManager& getFormatManager() { return formats; }

    std::function<void()> onTrackFinished; // called on the message thread

private:
    void run() override;
    void resetStretcher();
    void flushFifo();
    int produceChunk();
    void writeToFifo (const float* l, const float* r, int n);

    juce::AudioFormatManager formats;

    juce::CriticalSection sourceLock; // guards reader / resampler (feeder thread vs message thread)
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    std::unique_ptr<juce::ResamplingAudioSource> resampler;
    juce::File currentFile;
    double fileSampleRate = 44100.0;

    std::atomic<LiveAudioSource*> liveSource { nullptr };

    std::unique_ptr<RubberBand::RubberBandStretcher> stretcher;
    std::atomic<int> semitones { 0 };
    int appliedSemitones = 0;
    int toDrop = 0;
    std::atomic<bool> stretcherResetNeeded { true };

    double deviceRate = 48000.0;

    static constexpr int fifoSize = 1 << 15;
    juce::AbstractFifo fifo { fifoSize };
    juce::AudioBuffer<float> ring { 2, fifoSize };
    juce::SpinLock fifoResetLock;

    juce::AudioBuffer<float> work { 2, 8192 };
    juce::AudioBuffer<float> out { 2, 16384 };

    std::atomic<bool> playing { false };
    std::atomic<bool> endReached { false };
    std::atomic<double> positionSec { 0.0 }, lengthSec { 0.0 };
    std::atomic<juce::int64> framesPlayedSinceSeek { 0 };
    std::atomic<double> seekBaseSec { 0.0 };

    juce::WaitableEvent wake;
};
