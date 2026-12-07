#pragma once

#include <JuceHeader.h>

// Records the final mix (what goes to the speaker / phone) to a WAV file on a background thread.
class Recorder
{
public:
    Recorder();
    ~Recorder();

    bool start (const juce::File& file, double sampleRate); // message thread
    void stop();
    bool isRecording() const { return active.load(); }
    juce::File getFile() const { return file; }
    double getSeconds() const { return active ? (double) frames.load() / rate : 0.0; }

    void push (const float* const* data, int numSamples); // audio thread

    static juce::File getDefaultFolder();

private:
    juce::TimeSliceThread writerThread { "recorder" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    juce::CriticalSection writerLock;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> activeWriter { nullptr };
    std::atomic<bool> active { false };
    std::atomic<juce::int64> frames { 0 };
    double rate = 48000.0;
    juce::File file;
};
