#include "PluginRack.h"
#include "Text.h"

namespace
{
    class PluginEditorWindow : public juce::DocumentWindow
    {
    public:
        PluginEditorWindow (const juce::String& title, juce::AudioProcessorEditor* editor)
            : DocumentWindow (title, juce::Colours::black, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (editor, true);
            setResizable (editor->isResizable(), false);
            setAlwaysOnTop (true);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { setVisible (false); }
    };

    juce::File getAppDataDir()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("H2 Live Studio");
        dir.createDirectory();
        return dir;
    }
}

PluginRack::PluginRack()
{
    juce::addDefaultFormatsToManager (formatManager);

    // Remember what was found last time so the user doesn't have to rescan.
    if (auto xml = juce::parseXML (getAppDataDir().getChildFile ("plugins.xml")))
        knownPlugins.recreateFromXml (*xml);
}

PluginRack::~PluginRack()
{
    if (scanThread != nullptr)
        scanThread->stopThread (10000);
    closeAllEditors();
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& s : slots)
        s.instance.reset();
}

void PluginRack::prepareInstance (juce::AudioPluginInstance& p, Slot& s)
{
    // Ask for a plain stereo in / stereo out layout; fall back to whatever the plugin offers.
    auto stereo = juce::AudioChannelSet::stereo();
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (stereo);
    layout.outputBuses.add (stereo);
    if (! p.setBusesLayout (layout))
    {
        layout.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
        layout.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
        p.setBusesLayout (layout); // ok if this fails too: we adapt below
    }

    p.setRateAndBufferSizeDetails (sr, maxBlock);
    p.prepareToPlay (sr, maxBlock);
    p.setNonRealtime (false);

    const int chans = juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
    s.scratch.setSize (chans, maxBlock, false, true, false);
}

void PluginRack::prepare (double sampleRate, int maxBlockSize)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    sr = sampleRate;
    maxBlock = maxBlockSize;
    for (auto& s : slots)
        if (s.instance != nullptr)
        {
            s.instance->releaseResources();
            prepareInstance (*s.instance, s);
        }
}

void PluginRack::releaseResources()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& s : slots)
        if (s.instance != nullptr)
            s.instance->releaseResources();
}

void PluginRack::process (juce::AudioBuffer<float>& stereo, int numSamples)
{
    const juce::SpinLock::ScopedTryLockType tl (lock);
    if (! tl.isLocked())
        return; // a slot is being changed right now: pass the voice through untouched

    for (auto& s : slots)
    {
        auto* p = s.instance.get();
        if (p == nullptr || s.bypassed.load())
            continue;

        const int ins = p->getTotalNumInputChannels();
        const int outs = p->getTotalNumOutputChannels();
        if (outs == 0 || numSamples > s.scratch.getNumSamples())
            continue;

        juce::AudioBuffer<float> buf (s.scratch.getArrayOfWritePointers(), s.scratch.getNumChannels(), numSamples);

        if (ins >= 2)
        {
            buf.copyFrom (0, 0, stereo, 0, 0, numSamples);
            buf.copyFrom (1, 0, stereo, 1, 0, numSamples);
            for (int ch = 2; ch < buf.getNumChannels(); ++ch) buf.clear (ch, 0, numSamples);
        }
        else
        {
            // mono plugin: feed L+R average
            buf.copyFrom (0, 0, stereo.getReadPointer (0), numSamples, 0.5f);
            buf.addFrom (0, 0, stereo, 1, 0, numSamples, 0.5f);
            for (int ch = 1; ch < buf.getNumChannels(); ++ch) buf.clear (ch, 0, numSamples);
        }

        p->processBlock (buf, emptyMidi);
        emptyMidi.clear();

        stereo.copyFrom (0, 0, buf, 0, 0, numSamples);
        stereo.copyFrom (1, 0, buf, outs >= 2 ? 1 : 0, 0, numSamples);
    }
}

bool PluginRack::loadPlugin (int slot, const juce::PluginDescription& desc, juce::String& error)
{
    if (! juce::isPositiveAndBelow (slot, numSlots))
        return false;

    auto instance = formatManager.createPluginInstance (desc, sr, maxBlock, error);
    if (instance == nullptr)
        return false;

    prepareInstance (*instance, slots[(size_t) slot]);

    std::unique_ptr<juce::AudioPluginInstance> old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        slots[(size_t) slot].editorWindow.reset();
        old = std::move (slots[(size_t) slot].instance);
        slots[(size_t) slot].instance = std::move (instance);
        slots[(size_t) slot].bypassed.store (false);
    }
    old.reset(); // destroyed outside the lock

    if (onChange) onChange();
    return true;
}

void PluginRack::clearSlot (int slot)
{
    if (! juce::isPositiveAndBelow (slot, numSlots))
        return;

    std::unique_ptr<juce::AudioPluginInstance> old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        slots[(size_t) slot].editorWindow.reset();
        old = std::move (slots[(size_t) slot].instance);
    }
    old.reset();
    if (onChange) onChange();
}

void PluginRack::setBypassed (int slot, bool b)
{
    if (juce::isPositiveAndBelow (slot, numSlots))
        slots[(size_t) slot].bypassed.store (b);
    if (onChange) onChange();
}

bool PluginRack::isBypassed (int slot) const
{
    return juce::isPositiveAndBelow (slot, numSlots) && slots[(size_t) slot].bypassed.load();
}

juce::String PluginRack::getSlotName (int slot) const
{
    if (auto* p = getInstance (slot))
        return p->getName();
    return {};
}

juce::AudioPluginInstance* PluginRack::getInstance (int slot) const
{
    return juce::isPositiveAndBelow (slot, numSlots) ? slots[(size_t) slot].instance.get() : nullptr;
}

int PluginRack::getTotalLatencySamples() const
{
    int total = 0;
    for (auto& s : slots)
        if (s.instance != nullptr && ! s.bypassed.load())
            total += s.instance->getLatencySamples();
    return total;
}

void PluginRack::showEditor (int slot)
{
    auto* p = getInstance (slot);
    if (p == nullptr)
        return;

    auto& s = slots[(size_t) slot];
    if (s.editorWindow != nullptr)
    {
        s.editorWindow->setVisible (true);
        s.editorWindow->toFront (true);
        return;
    }

    juce::AudioProcessorEditor* editor = p->hasEditor() ? p->createEditorIfNeeded() : nullptr;
    if (editor == nullptr)
        editor = new juce::GenericAudioProcessorEditor (*p);

    s.editorWindow = std::make_unique<PluginEditorWindow> (p->getName(), editor);
}

void PluginRack::closeAllEditors()
{
    for (auto& s : slots)
        s.editorWindow.reset();
}

//==============================================================================
juce::String PluginRack::getScanStatus() const
{
    const juce::ScopedLock sl (statusLock);
    return scanStatus;
}

void PluginRack::scanAsync (std::function<void()> onFinished)
{
    if (scanning.exchange (true))
        return;

    if (scanThread != nullptr)
        scanThread->stopThread (1000);

    struct ScanThread : juce::Thread
    {
        ScanThread (PluginRack& r, std::function<void()> cb) : Thread ("plugin-scan"), rack (r), done (std::move (cb)) {}

        void run() override
        {
            const auto pedal = getAppDataDir().getChildFile ("scan-in-progress.txt");

            for (auto* format : rack.formatManager.getFormats())
            {
                auto paths = format->getDefaultLocationsToSearch();
                juce::PluginDirectoryScanner scanner (rack.knownPlugins, *format, paths, true, pedal, true);

                juce::String name;
                while (! threadShouldExit())
                {
                    {
                        const juce::ScopedLock sl (rack.statusLock);
                        rack.scanStatus = "Đang quét: "_vi + scanner.getNextPluginFileThatWillBeScanned();
                    }
                    if (! scanner.scanNextFile (true, name))
                        break;
                }
            }

            if (auto xml = rack.knownPlugins.createXml())
                xml->writeTo (getAppDataDir().getChildFile ("plugins.xml"));

            {
                const juce::ScopedLock sl (rack.statusLock);
                rack.scanStatus = "Đã tìm thấy "_vi + juce::String (rack.knownPlugins.getNumTypes()) + " plugin";
            }
            rack.scanning.store (false);

            auto cb = done;
            juce::MessageManager::callAsync ([cb] { if (cb) cb(); });
        }

        PluginRack& rack;
        std::function<void()> done;
    };

    scanThread = std::make_unique<ScanThread> (*this, std::move (onFinished));
    scanThread->startThread();
}

//==============================================================================
juce::ValueTree PluginRack::toValueTree() const
{
    juce::ValueTree v ("Plugins");
    for (int i = 0; i < numSlots; ++i)
    {
        auto* p = getInstance (i);
        if (p == nullptr)
            continue;

        juce::ValueTree s ("Slot");
        s.setProperty ("index", i, nullptr);
        s.setProperty ("bypassed", isBypassed (i), nullptr);

        if (auto xml = p->getPluginDescription().createXml())
            s.setProperty ("desc", xml->toString (juce::XmlElement::TextFormat().singleLine()), nullptr);

        juce::MemoryBlock state;
        p->getStateInformation (state);
        s.setProperty ("state", state.toBase64Encoding(), nullptr);
        v.appendChild (s, nullptr);
    }
    return v;
}

void PluginRack::fromValueTree (const juce::ValueTree& v)
{
    for (auto s : v)
    {
        const int index = s["index"];
        juce::PluginDescription desc;
        if (auto xml = juce::parseXML (s["desc"].toString()))
            if (! desc.loadFromXml (*xml))
                continue;

        juce::String error;
        if (! loadPlugin (index, desc, error))
            continue;

        juce::MemoryBlock state;
        if (state.fromBase64Encoding (s["state"].toString()) && state.getSize() > 0)
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            if (auto* p = getInstance (index))
                p->setStateInformation (state.getData(), (int) state.getSize());
        }
        setBypassed (index, (bool) s["bypassed"]);
    }
}
