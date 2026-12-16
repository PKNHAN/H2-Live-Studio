#pragma once

#include <JuceHeader.h>

// Listens to the music bus and estimates the song's key (e.g. "Bbm") from its chroma,
// using Krumhansl–Kessler key profiles. Runs on its own thread; the audio thread only
// pushes samples into a FIFO.
class KeyDetector : private juce::Thread
{
public:
    KeyDetector();
    ~KeyDetector() override;

    void prepare (double sampleRate);
    void push (const float* left, const float* right, int numSamples); // audio thread
    void reset();                                                        // any thread: new song

    // -1 = not sure yet, 0..11 = C..B major, 12..23 = C..B minor
    int getKey() const { return key.load(); }
    float getConfidence() const { return confidence.load(); }

    static juce::String keyName (int key);
    // Bit i set = pitch class i allowed. Minor keys also allow the raised 7th (harmonic minor),
    // which most Vietnamese ballads/bolero use on the V chord.
    static juce::uint16 scaleMask (int key);
    static juce::String maskToNoteNames (juce::uint16 mask);

private:
    void run() override;
    void analyse();

    static constexpr int decimation = 4;
    static constexpr int fftOrder = 13;            // 8192 points at ~12 kHz = 1.5 Hz/bin
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int hop = fftSize / 2;

    double inputRate = 48000.0;
    double rate = 12000.0;

    juce::AbstractFifo fifo { 1 << 16 };
    std::vector<float> ring = std::vector<float> (1 << 16);
    float decimAcc = 0.0f;
    int decimCount = 0;
    std::vector<float> decimBlock = std::vector<float> (8192);

    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> frame = std::vector<float> ((size_t) fftSize);
    std::vector<float> fftData = std::vector<float> ((size_t) fftSize * 2);
    int frameFill = 0;

    std::array<double, 12> chroma {};
    double totalWeight = 0.0;
    int silentFrames = 0;
    std::atomic<bool> resetRequested { false };

    std::atomic<int> key { -1 };
    std::atomic<float> confidence { 0.0f };
};
