#include "Recorder.h"

Recorder::Recorder()
{
    writerThread.startThread();
}

Recorder::~Recorder()
{
    stop();
}

juce::File Recorder::getDefaultFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("H2 Live Studio").getChildFile ("Thu am");
    dir.createDirectory();
    return dir;
}

bool Recorder::start (const juce::File& f, double sampleRate)
{
    stop();

    f.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (f.createOutputStream());
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wav;
    auto options = juce::AudioFormatWriterOptions{}
                       .withSampleRate (sampleRate)
                       .withNumChannels (2)
                       .withBitsPerSample (24);
    auto w = wav.createWriterFor (stream, options);
    if (w == nullptr)
        return false;

    rate = sampleRate;
    file = f;
    frames = 0;

    const juce::ScopedLock sl (writerLock);
    writer = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w.release(), writerThread, 32768);
    activeWriter = writer.get();
    active = true;
    return true;
}

void Recorder::stop()
{
    active = false;
    {
        const juce::ScopedLock sl (writerLock);
        activeWriter = nullptr;
    }
    // The audio thread may still be inside push() for one block; wait a moment before deleting.
    juce::Thread::sleep (30);
    const juce::ScopedLock sl (writerLock);
    writer.reset(); // flushes and closes the file
}

void Recorder::push (const float* const* data, int numSamples)
{
    if (auto* w = activeWriter.load())
    {
        w->write (data, numSamples);
        frames += numSamples;
    }
}
