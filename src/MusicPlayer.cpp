#include "MusicPlayer.h"
#include <rubberband/RubberBandStretcher.h>

using RubberBand::RubberBandStretcher;

MusicPlayer::MusicPlayer() : Thread ("music-feeder")
{
    formats.registerBasicFormats();
    startThread (juce::Thread::Priority::high);
}

MusicPlayer::~MusicPlayer()
{
    signalThreadShouldExit();
    wake.signal();
    stopThread (3000);
}

void MusicPlayer::prepare (double deviceSampleRate)
{
    const juce::ScopedLock sl (sourceLock);
    deviceRate = deviceSampleRate;
    if (resampler != nullptr)
    {
        resampler->setResamplingRatio (fileSampleRate / deviceRate);
        resampler->prepareToPlay (2048, deviceRate);
    }
    stretcher.reset();
    stretcherResetNeeded = true;
    flushFifo();
}

juce::File MusicPlayer::getCurrentFile() const
{
    const juce::ScopedLock sl (sourceLock);
    return currentFile;
}

bool MusicPlayer::load (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return false;

    {
        const juce::ScopedLock sl (sourceLock);
        fileSampleRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
        lengthSec = (double) reader->lengthInSamples / fileSampleRate;

        resampler.reset();
        readerSource = std::make_unique<juce::AudioFormatReaderSource> (reader.release(), true);
        resampler = std::make_unique<juce::ResamplingAudioSource> (readerSource.get(), false, 2);
        resampler->setResamplingRatio (fileSampleRate / deviceRate);
        resampler->prepareToPlay (2048, deviceRate);
        currentFile = file;
        stretcherResetNeeded = true;
        seekBaseSec = 0.0;
        framesPlayedSinceSeek = 0;
        positionSec = 0.0;
        endReached = false;
    }
    flushFifo();
    wake.signal();
    return true;
}

void MusicPlayer::play()       { playing = true; wake.signal(); }
void MusicPlayer::pause()      { playing = false; }
void MusicPlayer::togglePlay() { if (playing) pause(); else play(); }

void MusicPlayer::stop()
{
    playing = false;
    seek (0.0);
}

void MusicPlayer::seek (double seconds)
{
    {
        const juce::ScopedLock sl (sourceLock);
        if (readerSource == nullptr)
            return;
        seconds = juce::jlimit (0.0, juce::jmax (0.0, lengthSec.load() - 0.05), seconds);
        readerSource->setNextReadPosition ((juce::int64) (seconds * fileSampleRate));
        resampler->flushBuffers();
        stretcherResetNeeded = true;
        seekBaseSec = seconds;
        framesPlayedSinceSeek = 0;
        positionSec = seconds;
        endReached = false;
    }
    flushFifo();
    wake.signal();
}

void MusicPlayer::setSemitones (int s)
{
    semitones = juce::jlimit (-12, 12, s);
    wake.signal();
}

void MusicPlayer::setLiveSource (LiveAudioSource* src)
{
    liveSource = src;
    stretcherResetNeeded = true;
    flushFifo();
    wake.signal();
}

void MusicPlayer::flushFifo()
{
    const juce::SpinLock::ScopedLockType sl (fifoResetLock);
    fifo.reset();
}

void MusicPlayer::writeToFifo (const float* l, const float* r, int n)
{
    int written = 0;
    while (written < n && ! threadShouldExit())
    {
        const auto scope = fifo.write (n - written);
        if (scope.blockSize1 + scope.blockSize2 == 0)
        {
            wait (3); // FIFO full: let the audio thread drain it
            continue;
        }
        if (scope.blockSize1 > 0)
        {
            ring.copyFrom (0, scope.startIndex1, l + written, scope.blockSize1);
            ring.copyFrom (1, scope.startIndex1, r + written, scope.blockSize1);
        }
        if (scope.blockSize2 > 0)
        {
            ring.copyFrom (0, scope.startIndex2, l + written + scope.blockSize1, scope.blockSize2);
            ring.copyFrom (1, scope.startIndex2, r + written + scope.blockSize1, scope.blockSize2);
        }
        written += scope.blockSize1 + scope.blockSize2;
    }
}

void MusicPlayer::resetStretcher()
{
    stretcher = std::make_unique<RubberBandStretcher> (
        (size_t) deviceRate, 2,
        RubberBandStretcher::OptionProcessRealTime
            | RubberBandStretcher::OptionEngineFiner
            | RubberBandStretcher::OptionPitchHighConsistency
            | RubberBandStretcher::OptionChannelsTogether);
    appliedSemitones = semitones.load();
    stretcher->setPitchScale (std::pow (2.0, appliedSemitones / 12.0));

    // Prime with silence so the first real samples come out without a gap.
    const auto pad = (int) stretcher->getPreferredStartPad();
    if (pad > 0)
    {
        work.setSize (2, juce::jmax (pad, 8192), false, true, true);
        work.clear();
        stretcher->process (work.getArrayOfReadPointers(), (size_t) pad, false);
    }
    toDrop = (int) stretcher->getStartDelay();
    stretcherResetNeeded = false;
}

// Produces one chunk of output into the FIFO. Returns frames produced (0 = nothing to do).
int MusicPlayer::produceChunk()
{
    constexpr int chunk = 1024;
    auto* live = liveSource.load();

    // 1. get raw audio at device rate into `work`
    int got = 0;
    {
        const juce::ScopedLock sl (sourceLock);
        if (work.getNumSamples() < chunk)
            work.setSize (2, 8192, false, true, true);

        if (live != nullptr)
        {
            got = live->read (work.getWritePointer (0), work.getWritePointer (1), chunk);
            if (got == 0)
                return 0;
        }
        else
        {
            if (! playing.load() || resampler == nullptr || endReached.load())
                return 0;

            juce::AudioSourceChannelInfo info (&work, 0, chunk);
            resampler->getNextAudioBlock (info);
            got = chunk;

            if (readerSource->getNextReadPosition() >= readerSource->getTotalLength())
            {
                endReached = true;
                playing = false;
                juce::MessageManager::callAsync ([this] { if (onTrackFinished) onTrackFinished(); });
            }
        }
    }

    // 2. key change (or straight through when the key is unchanged)
    const int wanted = semitones.load();
    if (wanted == 0 && appliedSemitones == 0)
    {
        stretcher.reset();
        writeToFifo (work.getReadPointer (0), work.getReadPointer (1), got);
        return got;
    }

    if (stretcher == nullptr || stretcherResetNeeded.load())
        resetStretcher();

    if (wanted != appliedSemitones)
    {
        appliedSemitones = wanted;
        stretcher->setPitchScale (std::pow (2.0, wanted / 12.0));
    }

    stretcher->process (work.getArrayOfReadPointers(), (size_t) got, false);

    int produced = 0;
    for (int avail = stretcher->available(); avail > 0; avail = stretcher->available())
    {
        const int n = juce::jmin (avail, out.getNumSamples());
        stretcher->retrieve (out.getArrayOfWritePointers(), (size_t) n);

        int offset = 0;
        if (toDrop > 0)
        {
            offset = juce::jmin (toDrop, n);
            toDrop -= offset;
        }
        if (n - offset > 0)
            writeToFifo (out.getReadPointer (0) + offset, out.getReadPointer (1) + offset, n - offset);
        produced += n - offset;
    }
    return juce::jmax (produced, 1);
}

void MusicPlayer::run()
{
    while (! threadShouldExit())
    {
        // Keep roughly 150 ms buffered; more just adds delay to seeks and key changes.
        const int target = (int) (deviceRate * 0.15);
        if (fifo.getNumReady() < target)
        {
            if (produceChunk() > 0)
                continue;
        }
        wake.wait (5);
    }
}

void MusicPlayer::render (juce::AudioBuffer<float>& dest, int numSamples)
{
    dest.clear (0, numSamples);

    const juce::SpinLock::ScopedTryLockType tl (fifoResetLock);
    if (! tl.isLocked())
        return;

    const bool live = liveSource.load() != nullptr;
    if (! live && ! playing.load() && ! endReached.load())
    {
        // paused: keep the buffered audio for an instant resume
        return;
    }

    const auto scope = fifo.read (juce::jmin (numSamples, fifo.getNumReady()));
    for (int ch = 0; ch < 2; ++ch)
    {
        if (scope.blockSize1 > 0) dest.copyFrom (ch, 0, ring, ch, scope.startIndex1, scope.blockSize1);
        if (scope.blockSize2 > 0) dest.copyFrom (ch, scope.blockSize1, ring, ch, scope.startIndex2, scope.blockSize2);
    }

    const int got = scope.blockSize1 + scope.blockSize2;
    if (! live && got > 0)
    {
        framesPlayedSinceSeek += got;
        positionSec = seekBaseSec.load() + (double) framesPlayedSinceSeek.load() / deviceRate;
    }
}
