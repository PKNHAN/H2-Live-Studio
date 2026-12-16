#pragma once

#include <JuceHeader.h>
#include "Text.h"
#include "AudioEngine.h"
#include "OverlayWindow.h"

class YouTubePanel;

class H2LookAndFeel : public juce::LookAndFeel_V4
{
public:
    H2LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
};

// A labelled knob bound to an atomic float.
class Knob : public juce::Component
{
public:
    Knob (const juce::String& name, std::atomic<float>& target, double min, double max, double step,
          const juce::String& suffix, double defaultValue);
    void resized() override;
    void refresh();

    juce::Slider slider;
private:
    juce::Label label;
    std::atomic<float>& value;
};

class LevelMeter : public juce::Component
{
public:
    void setLevel (float l) { level = juce::jmax (l, level * 0.9f); repaint(); }
    void paint (juce::Graphics&) override;
private:
    float level = 0.0f;
};

class MainComponent : public juce::Component, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void saveSettings();

private:
    void timerCallback() override;
    void loadSettings();
    void showAudioSettings();
    void refreshPluginRows();
    void choosePluginForSlot (int slot);
    void autoSetupFreePlugins();
    void updateToggleButtons();
    void refreshMicChannels();
    void updateScale();
    void addMusicFiles();
    void playIndex (int index);
    void padClicked (int pad, bool assign);

    H2LookAndFeel lnf;
    AudioEngine engine;
    juce::ApplicationProperties appProps;
    OverlaySettings overlaySettings;
    std::unique_ptr<OverlayWindow> overlayWindow;

    // header
    juce::Label title { {}, "H2 Live Studio" }, statusLabel;
    juce::TextButton audioButton { "Cài đặt âm thanh"_vi }, scanButton { "Quét plugin"_vi }, recordButton { "Ghi âm"_vi };
    LevelMeter micMeter, outMeterL, outMeterR;
    juce::Label micMeterLabel { {}, "MIC" }, outMeterLabel { {}, "RA" }, clipLabel;

    // big toggles + pads
    juce::TextButton micButton { "MIC  [1]" }, fxButton { "VANG  [2]" }, tuneButton { "TUNE  [3]" };
    std::array<juce::TextButton, SfxBank::numPads> padButtons;

    // voice panel
    juce::Label voiceTitle { {}, "Giọng hát"_vi };
    juce::OwnedArray<Knob> knobs;
    juce::ComboBox micChannelBox;

    // plugin rack
    juce::Label rackTitle { {}, "Plugin xử lý giọng (VST3)"_vi };
    juce::TextButton autoSetupButton { "Tự cài plugin miễn phí"_vi };
    juce::ComboBox scaleBox;
    juce::Label scaleInfo;
    juce::uint16 appliedScaleMask = 0;
    struct PluginRow
    {
        juce::TextButton name, open { "Mở"_vi }, bypass { "Bật"_vi }, remove { "X" };
    };
    std::array<PluginRow, PluginRack::numSlots> pluginRows;

    // right side tabs
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };

    // music tab
    class MusicTab;
    std::unique_ptr<MusicTab> musicTab;
    YouTubePanel* youTubePanel = nullptr;

    // bottom bar
    Knob* musicKnob = nullptr;
    Knob* masterKnob = nullptr;
    Knob* sfxKnob = nullptr;
    juce::Label toneLabel { {}, "Tone nhạc"_vi }, toneValue;
    juce::TextButton toneDown { "-" }, toneUp { "+" };
    juce::ToggleButton limiterToggle { "Chống vỡ tiếng"_vi };

    juce::StringArray playlist;
    int playingIndex = -1;
    int autosaveCounter = 0;
    juce::String micChannelKey;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
