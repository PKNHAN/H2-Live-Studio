#include "KeyDetector.h"

namespace
{
    // Krumhansl–Kessler probe-tone profiles
    constexpr double majorProfile[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    constexpr double minorProfile[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* flatNames[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

    double correlate (const std::array<double, 12>& c, const double* profile, int tonic)
    {
        double meanC = 0, meanP = 0;
        for (int i = 0; i < 12; ++i) { meanC += c[(size_t) i]; meanP += profile[i]; }
        meanC /= 12.0; meanP /= 12.0;

        double num = 0, dc = 0, dp = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = c[(size_t) ((i + tonic) % 12)] - meanC;
            const double y = profile[i] - meanP;
            num += x * y; dc += x * x; dp += y * y;
        }
        return (dc > 0 && dp > 0) ? num / std::sqrt (dc * dp) : 0.0;
    }
}

KeyDetector::KeyDetector() : Thread ("key-detector")
{
    startThread (juce::Thread::Priority::low);
}

KeyDetector::~KeyDetector()
{
    stopThread (2000);
}

void KeyDetector::prepare (double sampleRate)
{
    inputRate = sampleRate;
    rate = sampleRate / decimation;
    reset();
}

void KeyDetector::reset()
{
    resetRequested = true;
    key = -1;
    confidence = 0.0f;
}

void KeyDetector::push (const float* l, const float* r, int n)
{
    // downmix + crude decimation (box filter); enough for chroma below 2 kHz
    int produced = 0;
    for (int i = 0; i < n && produced < (int) decimBlock.size(); ++i)
    {
        decimAcc += 0.5f * (l[i] + r[i]);
        if (++decimCount == decimation)
        {
            decimBlock[(size_t) produced++] = decimAcc / (float) decimation;
            decimAcc = 0.0f;
            decimCount = 0;
        }
    }

    const auto scope = fifo.write (juce::jmin (produced, fifo.getFreeSpace()));
    if (scope.blockSize1 > 0) std::copy_n (decimBlock.data(), scope.blockSize1, ring.data() + scope.startIndex1);
    if (scope.blockSize2 > 0) std::copy_n (decimBlock.data() + scope.blockSize1, scope.blockSize2, ring.data() + scope.startIndex2);
}

void KeyDetector::run()
{
    int sinceDecision = 0;

    while (! threadShouldExit())
    {
        if (resetRequested.exchange (false))
        {
            chroma.fill (0.0);
            totalWeight = 0.0;
            frameFill = 0;
            fifo.reset();
        }

        const int ready = fifo.getNumReady();
        if (ready == 0)
        {
            wait (50);
            continue;
        }

        const int need = fftSize - frameFill;
        const auto scope = fifo.read (juce::jmin (ready, need));
        if (scope.blockSize1 > 0) std::copy_n (ring.data() + scope.startIndex1, scope.blockSize1, frame.data() + frameFill);
        if (scope.blockSize2 > 0) std::copy_n (ring.data() + scope.startIndex2, scope.blockSize2, frame.data() + frameFill + scope.blockSize1);
        frameFill += scope.blockSize1 + scope.blockSize2;

        if (frameFill < fftSize)
            continue;

        analyse();

        // slide by half a frame
        std::copy (frame.begin() + hop, frame.end(), frame.begin());
        frameFill = fftSize - hop;

        if (++sinceDecision >= 4 && totalWeight > 0.0) // re-decide about every 1.4 s of music
        {
            sinceDecision = 0;
            double best = -2.0, second = -2.0;
            int bestKey = -1;
            for (int k = 0; k < 24; ++k)
            {
                const double c = correlate (chroma, k < 12 ? majorProfile : minorProfile, k % 12);
                if (c > best) { second = best; best = c; bestKey = k; }
                else if (c > second) second = c;
            }
            // Relative major/minor share the same notes; don't let them count as "unsure".
            const bool enoughMusic = totalWeight > 20.0; // ~7 s of music
            if (enoughMusic && best > 0.55)
            {
                key = bestKey;
                confidence = (float) best;
            }
        }
    }
}

void KeyDetector::analyse()
{
    std::copy (frame.begin(), frame.end(), fftData.begin());
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    // skip near-silent frames (pauses, intros with no music)
    double energy = 0.0;
    for (int i = 0; i < fftSize; ++i) energy += (double) frame[(size_t) i] * frame[(size_t) i];
    if (energy / fftSize < 1.0e-6)
    {
        // ~2 s of silence = gap between songs (e.g. next YouTube video): start over
        if (++silentFrames > 6 && totalWeight > 0.0)
        {
            chroma.fill (0.0);
            totalWeight = 0.0;
            key = -1;
            confidence = 0.0f;
        }
        return;
    }
    silentFrames = 0;

    std::array<double, 12> frameChroma {};
    const double binHz = rate / fftSize;
    const int lo = (int) (60.0 / binHz);
    const int hi = juce::jmin (fftSize / 2 - 1, (int) (2000.0 / binHz));

    for (int b = lo; b <= hi; ++b)
    {
        // keep only local peaks so noise/drums don't smear the chroma
        const float m = fftData[(size_t) b];
        if (m <= fftData[(size_t) b - 1] || m < fftData[(size_t) b + 1])
            continue;
        const double freq = b * binHz;
        const double midi = 69.0 + 12.0 * std::log2 (freq / 440.0);
        const int pc = ((int) std::lround (midi) % 12 + 12) % 12;
        frameChroma[(size_t) pc] += std::sqrt ((double) m);
    }

    double sum = 0.0;
    for (auto v : frameChroma) sum += v;
    if (sum <= 0.0)
        return;

    // long memory (~40 s) so a single chord doesn't flip the key
    constexpr double decay = 0.995;
    for (int i = 0; i < 12; ++i)
        chroma[(size_t) i] = chroma[(size_t) i] * decay + frameChroma[(size_t) i] / sum;
    totalWeight = totalWeight * decay + 1.0;
}

juce::String KeyDetector::keyName (int k)
{
    if (k < 0 || k > 23)
        return "?";
    const int pc = k % 12;
    const bool minor = k >= 12;
    // spelling used by Vietnamese karaoke titles: flats for most keys
    const bool useFlat = minor ? (pc == 10 || pc == 3 || pc == 8 || pc == 5 || pc == 0 || pc == 7)
                               : (pc == 10 || pc == 3 || pc == 8 || pc == 1 || pc == 5);
    juce::String name = useFlat ? flatNames[pc] : noteNames[pc];
    return minor ? name + "m" : name;
}

juce::uint16 KeyDetector::scaleMask (int k)
{
    if (k < 0 || k > 23)
        return 0x0fff; // all 12 notes
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int minor[] = { 0, 2, 3, 5, 7, 8, 10, 11 };
    const int tonic = k % 12;
    juce::uint16 mask = 0;
    if (k < 12) for (int i : major) mask |= (juce::uint16) (1u << ((tonic + i) % 12));
    else        for (int i : minor) mask |= (juce::uint16) (1u << ((tonic + i) % 12));
    return mask;
}

juce::String KeyDetector::maskToNoteNames (juce::uint16 mask)
{
    juce::StringArray s;
    for (int i = 0; i < 12; ++i)
        if (mask & (1u << i)) s.add (noteNames[i]);
    return s.joinIntoString (" ");
}
