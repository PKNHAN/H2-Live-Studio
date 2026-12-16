// Tiny VST3 used only to test PluginRack: output = input * (2 + 0.01 * number of held MIDI notes).
#include <JuceHeader.h>

class TestGain : public juce::AudioProcessor
{
public:
    TestGain() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                                  .withOutput ("Out", juce::AudioChannelSet::stereo())) {}
    const juce::String getName() const override { return "H2TestGain"; }
    void prepareToPlay (double, int) override { prepared = true; }
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override
    {
        if (! prepared) { b.clear(); return; }
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            if (msg.isNoteOn()) held.insert (msg.getNoteNumber());
            else if (msg.isNoteOff()) held.erase (msg.getNoteNumber());
        }
        b.applyGain (2.0f + 0.01f * (float) held.size());
    }
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
    bool prepared = false;
    std::set<int> held;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TestGain(); }
