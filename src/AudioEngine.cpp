#include "AudioEngine.h"

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine()
{
    recorder.stop();
    music.setLiveSource (nullptr);
    loopback.stop();
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
}

void AudioEngine::initialise (const juce::XmlElement* saved)
{
    // 2 inputs (Mic 1 / Mic 2 of the card) and 2 outputs.
    juce::AudioDeviceManager::AudioDeviceSetup preferred;
    preferred.sampleRate = 48000.0;
    preferred.bufferSize = 128;

    const auto err = deviceManager.initialise (2, 2, saved, true, {}, &preferred);
    juce::ignoreUnused (err);

    // First run: prefer an ASIO driver if one is installed (lowest latency).
    if (saved == nullptr)
    {
        for (auto* type : deviceManager.getAvailableDeviceTypes())
        {
            if (type->getTypeName() == "ASIO")
            {
                type->scanForDevices();
                if (type->getDeviceNames().size() > 0)
                {
                    deviceManager.setCurrentAudioDeviceType ("ASIO", true);
                    auto setup = deviceManager.getAudioDeviceSetup();
                    setup.bufferSize = 128;
                    setup.sampleRate = 48000.0;
                    deviceManager.setAudioDeviceSetup (setup, true);
                }
                break;
            }
        }
    }

    deviceManager.addAudioCallback (this);
}

double AudioEngine::getLatencyMs() const
{
    if (auto* dev = const_cast<juce::AudioDeviceManager&> (deviceManager).getCurrentAudioDevice())
    {
        const double sr = dev->getCurrentSampleRate();
        if (sr > 0)
            return 1000.0 * (dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples()
                             + rack.getTotalLatencySamples()) / sr;
    }
    return 0.0;
}

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    const double sr = device->getCurrentSampleRate();
    const int block = device->getCurrentBufferSizeSamples();
    const int maxBlock = juce::jmax (block, 4096); // some drivers deliver bigger blocks than announced

    currentRate = sr;
    currentBlock = block;
    numIns = device->getActiveInputChannels().countNumberOfSetBits();
    numOuts = device->getActiveOutputChannels().countNumberOfSetBits();

    micMono.setSize (1, maxBlock);
    voiceBuf.setSize (2, maxBlock);
    musicBuf.setSize (2, maxBlock);
    sfxBuf.setSize (2, maxBlock);
    mixBuf.setSize (2, maxBlock);

    rack.prepare (sr, maxBlock);
    voice.prepare (sr, maxBlock);
    music.prepare (sr);
    sfx.prepare (sr);
    keyDetector.prepare (sr);

    limiter.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    limiter.setThreshold (-1.0f);
    limiter.setRelease (80.0f);

    for (auto* s : { &musicGain, &sfxGain, &masterGain, &micGate })
        s->reset (sr, 0.05);
}

void AudioEngine::audioDeviceStopped()
{
    rack.releaseResources();
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                                    float* const* outputs, int numOutputs,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    juce::ScopedNoDenormals noDenormals;

    if (numSamples > micMono.getNumSamples())
    {
        for (int ch = 0; ch < numOutputs; ++ch)
            if (outputs[ch] != nullptr) juce::FloatVectorOperations::clear (outputs[ch], numSamples);
        return;
    }

    // ---- voice
    auto* mic = micMono.getWritePointer (0);
    const int micCh = mix.micChannel.load();
    if (juce::isPositiveAndBelow (micCh, numInputs) && inputs[micCh] != nullptr)
        juce::FloatVectorOperations::copy (mic, inputs[micCh], numSamples);
    else
        juce::FloatVectorOperations::clear (mic, numSamples);

    micLevel = juce::jmax (juce::FloatVectorOperations::findMaximum (mic, numSamples),
                           -juce::FloatVectorOperations::findMinimum (mic, numSamples),
                           micLevel.load() * 0.85f);

    voice.process (mic, voiceBuf, numSamples);

    micGate.setTargetValue (mix.micOn.load() ? 1.0f : 0.0f);
    micGate.applyGain (voiceBuf, numSamples);

    // ---- music + effects
    music.render (musicBuf, numSamples);
    keyDetector.push (musicBuf.getReadPointer (0), musicBuf.getReadPointer (1), numSamples);
    sfx.render (sfxBuf, numSamples);

    musicGain.setTargetValue (juce::Decibels::decibelsToGain (mix.musicGainDb.load(), -60.0f));
    sfxGain.setTargetValue (juce::Decibels::decibelsToGain (mix.sfxGainDb.load(), -60.0f));
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (mix.masterGainDb.load(), -60.0f));
    musicGain.applyGain (musicBuf, numSamples);
    sfxGain.applyGain (sfxBuf, numSamples);

    // ---- mix
    for (int ch = 0; ch < 2; ++ch)
    {
        mixBuf.copyFrom (ch, 0, voiceBuf, ch, 0, numSamples);
        mixBuf.addFrom (ch, 0, musicBuf, ch, 0, numSamples);
        mixBuf.addFrom (ch, 0, sfxBuf, ch, 0, numSamples);
    }
    masterGain.applyGain (mixBuf, numSamples);

    // detect overs before the limiter catches them, so the UI can warn
    for (int ch = 0; ch < 2; ++ch)
    {
        auto r = juce::FloatVectorOperations::findMinAndMax (mixBuf.getReadPointer (ch), numSamples);
        if (r.getEnd() > 1.0f || r.getStart() < -1.0f)
            clipped = true;
    }

    if (mix.limiterOn.load())
    {
        juce::dsp::AudioBlock<float> block (mixBuf.getArrayOfWritePointers(), 2, (size_t) numSamples);
        limiter.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    outL = juce::jmax (mixBuf.getMagnitude (0, 0, numSamples), outL.load() * 0.85f);
    outR = juce::jmax (mixBuf.getMagnitude (1, 0, numSamples), outR.load() * 0.85f);

    recorder.push (mixBuf.getArrayOfReadPointers(), numSamples);

    // ---- outputs: everything to the chosen pair, other outputs silent
    const int pair = mix.outputPair.load();
    for (int ch = 0; ch < numOutputs; ++ch)
    {
        if (outputs[ch] == nullptr)
            continue;
        if (ch == pair * 2 || ch == pair * 2 + 1)
            juce::FloatVectorOperations::copy (outputs[ch], mixBuf.getReadPointer (ch - pair * 2), numSamples);
        else
            juce::FloatVectorOperations::clear (outputs[ch], numSamples);
    }
}

bool AudioEngine::startRecording()
{
    const auto name = "H2 Live " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ".wav";
    return recorder.start (Recorder::getDefaultFolder().getChildFile (name), currentRate.load());
}

void AudioEngine::stopRecording()
{
    recorder.stop();
}
