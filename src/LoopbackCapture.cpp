#include "LoopbackCapture.h"
#include "Text.h"

#if JUCE_WINDOWS && defined (H2_HAS_LOOPBACK)
 #include <windows.h>
 #include <mmdeviceapi.h>
 #include <audioclient.h>
 #include <mmreg.h>
 #include <ks.h>
 #include <ksmedia.h>
 #include <propsys.h>

namespace
{
    // PKEY_Device_FriendlyName, declared here to avoid needing INITGUID tricks.
    const PROPERTYKEY kFriendlyName = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 };
    const GUID kSubtypeFloat = { 0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 } };

    template <typename T>
    struct ComPtr
    {
        T* p = nullptr;
        ~ComPtr() { if (p) p->Release(); }
        T** operator&() { return &p; }
        T* operator->() const { return p; }
        explicit operator bool() const { return p != nullptr; }
    };

    juce::String getFriendlyName (IMMDevice* dev)
    {
        ComPtr<IPropertyStore> props;
        if (FAILED (dev->OpenPropertyStore (STGM_READ, &props)))
            return {};
        PROPVARIANT pv;
        PropVariantInit (&pv);
        juce::String name;
        if (SUCCEEDED (props->GetValue (kFriendlyName, &pv)) && pv.vt == VT_LPWSTR)
            name = juce::String (pv.pwszVal);
        PropVariantClear (&pv);
        return name;
    }

    struct ComInit
    {
        ComInit()  { ok = SUCCEEDED (CoInitializeEx (nullptr, COINIT_MULTITHREADED)); }
        ~ComInit() { if (ok) CoUninitialize(); }
        bool ok = false;
    };
}

struct LoopbackCapture::Impl : public juce::Thread
{
    Impl (LoopbackCapture& o, juce::String name) : Thread ("loopback-capture"), owner (o), wantedName (std::move (name)) {}
    ~Impl() override { stopThread (2000); }

    void run() override
    {
        ComInit com;

        ComPtr<IMMDeviceEnumerator> enumerator;
        if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                      __uuidof (IMMDeviceEnumerator), (void**) &enumerator)))
        { fail ("Không mở được hệ thống âm thanh Windows"_vi); return; }

        ComPtr<IMMDevice> device;
        if (wantedName.isEmpty())
        {
            if (FAILED (enumerator->GetDefaultAudioEndpoint (eRender, eConsole, &device)))
            { fail ("Không tìm thấy loa mặc định của Windows"_vi); return; }
        }
        else
        {
            ComPtr<IMMDeviceCollection> all;
            enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, &all);
            UINT count = 0;
            if (all) all->GetCount (&count);
            for (UINT i = 0; i < count && ! device; ++i)
            {
                IMMDevice* d = nullptr;
                if (SUCCEEDED (all->Item (i, &d)))
                {
                    if (getFriendlyName (d) == wantedName) device.p = d;
                    else d->Release();
                }
            }
            if (! device) { fail ("Không thấy thiết bị: "_vi + wantedName); return; }
        }

        ComPtr<IAudioClient> client;
        if (FAILED (device->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) &client)))
        { fail ("Không mở được thiết bị để thu"_vi); return; }

        WAVEFORMATEX* mix = nullptr;
        if (FAILED (client->GetMixFormat (&mix)))
        { fail ("Không đọc được định dạng âm thanh"_vi); return; }

        const int channels = mix->nChannels;
        const double rate = mix->nSamplesPerSec;
        bool isFloat = mix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
        int bits = mix->wBitsPerSample;
        if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE)
        {
            auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*> (mix);
            isFloat = IsEqualGUID (ext->SubFormat, kSubtypeFloat);
            bits = mix->wBitsPerSample;
        }

        const REFERENCE_TIME bufferDuration = 200000; // 20 ms
        const HRESULT hr = client->Initialize (AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                               bufferDuration, 0, mix, nullptr);
        if (FAILED (hr))
        {
            CoTaskMemFree (mix);
            fail ("Không khởi động được chế độ thu loopback"_vi);
            return;
        }

        ComPtr<IAudioCaptureClient> capture;
        if (FAILED (client->GetService (__uuidof (IAudioCaptureClient), (void**) &capture)))
        { CoTaskMemFree (mix); fail ("Không lấy được luồng thu"_vi); return; }

        client->Start();
        owner.running = true;

        juce::HeapBlock<float> converted (48000 * 8);

        while (! threadShouldExit())
        {
            UINT32 packet = 0;
            if (FAILED (capture->GetNextPacketSize (&packet)))
                break;

            if (packet == 0)
            {
                wait (4);
                continue;
            }

            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            if (FAILED (capture->GetBuffer (&data, &frames, &flags, nullptr, nullptr)))
                break;

            const int n = (int) std::min<UINT32> (frames, 48000u);
            const int total = n * channels;

            if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr)
                juce::FloatVectorOperations::clear (converted.get(), total);
            else if (isFloat && bits == 32)
                memcpy (converted.get(), data, sizeof (float) * (size_t) total);
            else if (bits == 16)
                for (int i = 0; i < total; ++i) converted[i] = reinterpret_cast<const int16_t*> (data)[i] / 32768.0f;
            else if (bits == 32)
                for (int i = 0; i < total; ++i) converted[i] = (float) (reinterpret_cast<const int32_t*> (data)[i] / 2147483648.0);
            else
                juce::FloatVectorOperations::clear (converted.get(), total);

            capture->ReleaseBuffer (frames);
            owner.pushCaptured (converted.get(), n, channels, rate);
        }

        client->Stop();
        CoTaskMemFree (mix);
        owner.running = false;
    }

    void fail (const juce::String& msg)
    {
        const juce::ScopedLock sl (errorLock);
        error = msg;
        owner.running = false;
    }

    LoopbackCapture& owner;
    juce::String wantedName;
    juce::CriticalSection errorLock;
    juce::String error;
};

bool LoopbackCapture::isSupported() { return true; }

juce::StringArray LoopbackCapture::getPlaybackDeviceNames()
{
    juce::StringArray names;
    ComInit com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof (IMMDeviceEnumerator), (void**) &enumerator)))
        return names;

    ComPtr<IMMDeviceCollection> all;
    enumerator->EnumAudioEndpoints (eRender, DEVICE_STATE_ACTIVE, &all);
    UINT count = 0;
    if (all) all->GetCount (&count);
    for (UINT i = 0; i < count; ++i)
    {
        IMMDevice* d = nullptr;
        if (SUCCEEDED (all->Item (i, &d)))
        {
            names.add (getFriendlyName (d));
            d->Release();
        }
    }
    return names;
}

bool LoopbackCapture::start (const juce::String& name, double rate, juce::String& error)
{
    stop();
    deviceName = name;
    targetRate = rate;
    fifo.reset();
    interpL.reset();
    interpR.reset();

    impl = std::make_unique<Impl> (*this, name);
    impl->startThread (juce::Thread::Priority::high);

    // wait briefly to report immediate failures
    for (int i = 0; i < 50 && ! running.load() && impl->isThreadRunning(); ++i)
        juce::Thread::sleep (10);

    if (! running.load())
    {
        const juce::ScopedLock sl (impl->errorLock);
        error = impl->error.isNotEmpty() ? impl->error : juce::String ("Không thu được âm thanh"_vi);
        impl.reset();
        return false;
    }
    return true;
}

void LoopbackCapture::stop()
{
    impl.reset();
    running = false;
}

#else  // ---------------------------------------------------------------- non-Windows stub

struct LoopbackCapture::Impl {};
bool LoopbackCapture::isSupported() { return false; }
juce::StringArray LoopbackCapture::getPlaybackDeviceNames() { return {}; }
bool LoopbackCapture::start (const juce::String&, double, juce::String& error)
{
    error = "Chỉ hỗ trợ trên Windows"_vi;
    return false;
}
void LoopbackCapture::stop() { running = false; }

#endif

//==============================================================================
LoopbackCapture::LoopbackCapture() = default;
LoopbackCapture::~LoopbackCapture() { stop(); }

void LoopbackCapture::pushCaptured (const float* interleaved, int numFrames, int numChannels, double rate)
{
    if (numFrames <= 0 || numChannels <= 0)
        return;

    numFrames = juce::jmin (numFrames, deinterleaved.getNumSamples());
    auto* l = deinterleaved.getWritePointer (0);
    auto* r = deinterleaved.getWritePointer (1);
    float peak = 0.0f;
    for (int i = 0; i < numFrames; ++i)
    {
        l[i] = interleaved[i * numChannels];
        r[i] = interleaved[i * numChannels + (numChannels > 1 ? 1 : 0)];
        peak = juce::jmax (peak, std::abs (l[i]), std::abs (r[i]));
    }
    level = juce::jmax (peak, level.load() * 0.9f);

    const float* srcL = l;
    const float* srcR = r;
    int frames = numFrames;
    if (std::abs (rate - targetRate) > 1.0)
    {
        const double ratio = rate / targetRate;
        frames = juce::jmin ((int) (numFrames / ratio), resampled.getNumSamples());
        interpL.process (ratio, l, resampled.getWritePointer (0), frames);
        interpR.process (ratio, r, resampled.getWritePointer (1), frames);
        srcL = resampled.getReadPointer (0);
        srcR = resampled.getReadPointer (1);
    }

    // If the reader has stalled, drop new audio rather than touching the reader's side.
    const auto scope = fifo.write (juce::jmin (frames, fifo.getFreeSpace()));
    if (scope.blockSize1 > 0)
    {
        ring.copyFrom (0, scope.startIndex1, srcL, scope.blockSize1);
        ring.copyFrom (1, scope.startIndex1, srcR, scope.blockSize1);
    }
    if (scope.blockSize2 > 0)
    {
        ring.copyFrom (0, scope.startIndex2, srcL + scope.blockSize1, scope.blockSize2);
        ring.copyFrom (1, scope.startIndex2, srcR + scope.blockSize1, scope.blockSize2);
    }
}

int LoopbackCapture::read (float* left, float* right, int numFrames)
{
    // Clock drift between Windows and the ASIO card: never let more than ~250 ms pile up.
    if (fifo.getNumReady() > (int) (targetRate * 0.25))
        fifo.read (fifo.getNumReady() - (int) (targetRate * 0.08)); // discard the oldest audio

    const auto scope = fifo.read (juce::jmin (numFrames, fifo.getNumReady()));
    if (scope.blockSize1 > 0)
    {
        juce::FloatVectorOperations::copy (left, ring.getReadPointer (0, scope.startIndex1), scope.blockSize1);
        juce::FloatVectorOperations::copy (right, ring.getReadPointer (1, scope.startIndex1), scope.blockSize1);
    }
    if (scope.blockSize2 > 0)
    {
        juce::FloatVectorOperations::copy (left + scope.blockSize1, ring.getReadPointer (0, scope.startIndex2), scope.blockSize2);
        juce::FloatVectorOperations::copy (right + scope.blockSize1, ring.getReadPointer (1, scope.startIndex2), scope.blockSize2);
    }
    return scope.blockSize1 + scope.blockSize2;
}
