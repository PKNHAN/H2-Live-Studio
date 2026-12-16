#pragma once

#include <JuceHeader.h>

// A short chain of VST3 effect plugins (auto-tune, compressor, EQ...) applied to the voice.
// Plugins are loaded/unloaded on the message thread; the audio thread only ever try-locks,
// so a slot that is being swapped is simply skipped for one block instead of blocking audio.
class PluginRack
{
public:
    static constexpr int numSlots = 6;

    PluginRack();
    ~PluginRack();

    juce::AudioPluginFormatManager& getFormatManager() { return formatManager; }
    juce::KnownPluginList& getKnownPlugins() { return knownPlugins; }

    void prepare (double sampleRate, int maxBlockSize);
    void releaseResources();

    // Audio thread. Buffer has 2 channels.
    void process (juce::AudioBuffer<float>& stereo, int numSamples);

    // Message thread.
    bool loadPlugin (int slot, const juce::PluginDescription&, juce::String& error);
    void clearSlot (int slot);
    void setBypassed (int slot, bool);
    bool isBypassed (int slot) const;
    juce::String getSlotName (int slot) const;
    juce::AudioPluginInstance* getInstance (int slot) const;
    int getTotalLatencySamples() const;

    void showEditor (int slot);
    void closeAllEditors();

    // Scanning of the standard VST3 folders, run on a background thread.
    void scanAsync (std::function<void()> onFinished);
    bool isScanning() const { return scanning.load(); }
    juce::String getScanStatus() const;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

    // Allowed notes for pitch correction (bit i = pitch class i, C = 0). Message thread.
    // Applied to each plugin either through per-note parameters (if the plugin exposes them)
    // or as held MIDI notes (plugins with MIDI input, e.g. Graillon with "MIDI In" switched on).
    void setScaleMask (juce::uint16 mask);
    juce::uint16 getScaleMask() const { return scaleMask.load(); }
    juce::String describeScaleRouting (int slot) const; // for the UI: how the scale reaches this plugin

    std::function<void()> onChange; // fired on the message thread when slots change

private:
    struct Slot
    {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        std::atomic<bool> bypassed { false };
        juce::AudioBuffer<float> scratch;
        std::unique_ptr<juce::DocumentWindow> editorWindow;
        std::array<juce::AudioProcessorParameter*, 12> noteParams {};
        bool hasNoteParams = false;
        juce::uint16 sentMidiMask = 0;
        juce::MidiBuffer midi;
    };

    void findNoteParams (Slot&);
    void applyScaleToParams (Slot&);

    void prepareInstance (juce::AudioPluginInstance&, Slot&);

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    std::array<Slot, numSlots> slots;
    mutable juce::SpinLock lock;
    juce::MidiBuffer emptyMidi;
    std::atomic<juce::uint16> scaleMask { 0x0fff };

    double sr = 48000.0;
    int maxBlock = 512;

    std::atomic<bool> scanning { false };
    mutable juce::CriticalSection statusLock;
    juce::String scanStatus;
    std::unique_ptr<juce::Thread> scanThread;
};
