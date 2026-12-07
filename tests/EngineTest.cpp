// Offline checks for the DSP parts (no audio device needed).
#include <JuceHeader.h>
#include "VoiceChain.h"
#include "PluginRack.h"
#include "MusicPlayer.h"
#include "SfxBank.h"

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  OK   " : "  FAIL ") << what << std::endl;
    if (! ok) ++failures;
}

static bool allFinite (const juce::AudioBuffer<float>& b, int n)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (b.getSample (ch, i))) return false;
    return true;
}

static juce::File writeTestTone (double sr, double freq, double seconds)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("h2_test_tone.wav");
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (16));
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    for (int i = 0; i < n; ++i)
    {
        const float s = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * i / sr);
        b.setSample (0, i, s);
        b.setSample (1, i, s);
    }
    w->writeFromAudioSampleBuffer (b, 0, n);
    return f;
}

// crude pitch estimate by zero crossings
static double estimateFreq (const float* x, int n, double sr)
{
    int crossings = 0;
    for (int i = 1; i < n; ++i)
        if (x[i - 1] <= 0.0f && x[i] > 0.0f) ++crossings;
    return crossings * sr / n;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;
    const int block = 128;

    std::cout << "VoiceChain" << std::endl;
    {
        VoiceParams p;
        PluginRack rack;
        VoiceChain v (p, rack);
        v.prepare (sr, 4096);

        juce::AudioBuffer<float> mono (1, block), out (2, block);
        juce::Random rnd (1);
        float peak = 0.0f;
        bool finite = true;
        for (int b = 0; b < 400; ++b)
        {
            for (int i = 0; i < block; ++i)
                mono.setSample (0, i, 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (b * block + i) / sr)
                                       + 0.01f * (rnd.nextFloat() - 0.5f));
            v.process (mono.getWritePointer (0), out, block);
            finite = finite && allFinite (out, block);
            peak = juce::jmax (peak, out.getMagnitude (0, block));
        }
        check (finite, "output has no NaN/inf");
        check (peak > 0.05f && peak < 4.0f, "voice comes through at a sane level (peak " + juce::String (peak, 3) + ")");
        check (v.getGainReductionDb() < 0.0f, "compressor is reducing gain (" + juce::String (v.getGainReductionDb(), 1) + " dB)");

        // silence in -> gate keeps it quiet, reverb/echo tails decay
        for (int b = 0; b < 2000; ++b)
        {
            mono.clear();
            v.process (mono.getWritePointer (0), out, block);
        }
        check (out.getMagnitude (0, block) < 0.001f, "tails decay to silence");
    }

    std::cout << "MusicPlayer" << std::endl;
    for (int semis : { 0, 3, -2 })
    {
        MusicPlayer m;
        m.prepare (sr);
        const auto file = writeTestTone (44100.0, 440.0, 4.0);
        check (m.load (file), "loads WAV (tone " + juce::String (semis) + ")");
        m.setSemitones (semis);
        m.play();

        juce::AudioBuffer<float> out (2, block);
        juce::AudioBuffer<float> collected (1, (int) sr * 2);
        int got = 0;
        // simulate ~2.5 s of real-time callbacks
        for (int b = 0; b < (int) (sr * 2.5 / block); ++b)
        {
            m.render (out, block);
            juce::Thread::sleep (2);
            if (b * block > sr * 0.5 && got + block <= collected.getNumSamples())
            {
                collected.copyFrom (0, got, out, 0, 0, block);
                got += block;
            }
        }
        const double expected = 440.0 * std::pow (2.0, semis / 12.0);
        const double f = estimateFreq (collected.getReadPointer (0), got, sr);
        check (collected.getMagnitude (0, got) > 0.2f, "music is audible");
        check (std::abs (f - expected) < expected * 0.03, "pitch " + juce::String (f, 1) + " Hz, expected " + juce::String (expected, 1));
        check (m.getPositionSeconds() > 1.5, "position advances (" + juce::String (m.getPositionSeconds(), 2) + " s)");
    }

    std::cout << "SfxBank" << std::endl;
    {
        SfxBank s;
        s.prepare (sr);
        const auto file = writeTestTone (44100.0, 1000.0, 0.5);
        check (s.assign (0, file), "assigns pad");
        s.trigger (0);
        juce::AudioBuffer<float> out (2, block);
        s.render (out, block);
        check (out.getMagnitude (0, block) > 0.2f, "pad plays when triggered");
        for (int b = 0; b < 400; ++b) s.render (out, block);
        check (out.getMagnitude (0, block) == 0.0f, "pad stops at the end");
    }

    std::cout << (failures == 0 ? "ALL PASSED" : "FAILURES: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
