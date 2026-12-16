// Offline checks for the DSP parts (no audio device needed).
#include <JuceHeader.h>
#include "VoiceChain.h"
#include "PluginRack.h"
#include "MusicPlayer.h"
#include "SfxBank.h"
#include "KeyDetector.h"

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

    std::cout << "PluginRack (test VST3: x2 gain)" << std::endl;
    {
        const juce::File vst3 (juce::String (H2_TEST_PLUGIN_PATH));
        PluginRack rack;
        juce::OwnedArray<juce::PluginDescription> found;
        for (auto* fmt : rack.getFormatManager().getFormats())
            if (fmt->getName() == "VST3")
                fmt->findAllTypesForFile (found, vst3.getFullPathName());
        check (found.size() == 1, "test plugin found by scanner");

        rack.prepare (sr, 4096);
        juce::String err;
        check (found.size() == 1 && rack.loadPlugin (0, *found[0], err), "plugin loads " + err);

        juce::AudioBuffer<float> buf (2, block);
        float inPeak = 0, outPeak = 0;
        for (int b = 0; b < 50; ++b)
        {
            for (int i = 0; i < block; ++i)
            {
                const float v = 0.2f * (float) std::sin (0.05 * (b * block + i));
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            inPeak = buf.getMagnitude (0, 0, block);
            rack.process (buf, block);
            outPeak = buf.getMagnitude (0, 0, block);
        }
        check (std::abs (outPeak / juce::jmax (inPeak, 1.0e-6f) - 2.6f) < 0.03f,
               "audio passes through plugin, 60 notes held for 12-note scale (ratio " + juce::String (outPeak / inPeak, 3) + ")");

        rack.setScaleMask (KeyDetector::scaleMask (12 + 10)); // Bbm: 8 notes x 5 octaves
        for (int b = 0; b < 4; ++b)
        {
            for (int i = 0; i < block; ++i) { const float v = 0.2f * (float) std::sin (0.05 * i); buf.setSample (0, i, v); buf.setSample (1, i, v); }
            inPeak = buf.getMagnitude (0, 0, block);
            rack.process (buf, block);
            outPeak = buf.getMagnitude (0, 0, block);
        }
        check (std::abs (outPeak / inPeak - 2.4f) < 0.03f, "scale change sent as MIDI (ratio " + juce::String (outPeak / inPeak, 3) + ", want 2.40)");
        check (rack.describeScaleRouting (0) == "MIDI", "routing reported as MIDI");

        // device restart path
        rack.releaseResources();
        rack.prepare (sr, 4096);
        rack.process (buf, block);
        check (buf.getMagnitude (0, 0, block) > 0.0f, "still processing after device restart");
    }

    std::cout << "KeyDetector" << std::endl;
    {
        // chord progressions rendered as harmonic tones; expected keys
        struct Case { const char* name; std::vector<std::vector<int>> chords; int expected; };
        // pitch classes: C0 C#1 D2 D#3 E4 F5 F#6 G7 G#8 A9 A#10 B11
        const Case cases[] = {
            { "Bbm  (Bbm-Gb-Db-F)",  { { 10, 1, 5 }, { 6, 10, 1 }, { 1, 5, 8 }, { 5, 9, 0 } }, 12 + 10 },
            { "C    (C-G-Am-F)",     { { 0, 4, 7 }, { 7, 11, 2 }, { 9, 0, 4 }, { 5, 9, 0 } }, 0 },
            { "Am   (Am-Dm-E-Am)",   { { 9, 0, 4 }, { 2, 5, 9 }, { 4, 8, 11 }, { 9, 0, 4 } }, 12 + 9 },
            { "G    (G-D-Em-C)",     { { 7, 11, 2 }, { 2, 6, 9 }, { 4, 7, 11 }, { 0, 4, 7 } }, 7 },
        };
        for (auto& c : cases)
        {
            KeyDetector kd;
            kd.prepare (sr);
            juce::AudioBuffer<float> buf (2, block);
            double t = 0;
            const int blocksPerChord = (int) (sr * 1.5 / block);
            for (int rep = 0; rep < 6; ++rep)
                for (auto& chord : c.chords)
                    for (int b = 0; b < blocksPerChord; ++b)
                    {
                        for (int i = 0; i < block; ++i, t += 1.0 / sr)
                        {
                            float v = 0;
                            for (size_t n = 0; n < chord.size(); ++n)
                            {
                                const double f = 440.0 * std::pow (2.0, (chord[n] - 9 + (n == 0 ? -12 : 0)) / 12.0); // root an octave lower
                                for (int h = 1; h <= 4; ++h)
                                    v += (float) (0.08 / h * std::sin (2.0 * juce::MathConstants<double>::pi * f * h * t));
                            }
                            buf.setSample (0, i, v); buf.setSample (1, i, v);
                        }
                        kd.push (buf.getReadPointer (0), buf.getReadPointer (1), block);
                        if ((b & 31) == 0) juce::Thread::sleep (1);
                    }
            juce::Thread::sleep (800);
            const int k = kd.getKey();
            // relative major/minor share the same notes: accept either, but report it
            const bool sameNotes = KeyDetector::scaleMask (k) == KeyDetector::scaleMask (c.expected)
                                   || (k >= 0 && (KeyDetector::scaleMask (k) & 0x0fff) == (KeyDetector::scaleMask (c.expected) & ~0u));
            check (k == c.expected || sameNotes,
                   juce::String (c.name) + " -> " + KeyDetector::keyName (k) + " [" + KeyDetector::maskToNoteNames (KeyDetector::scaleMask (k)) + "]");
        }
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
