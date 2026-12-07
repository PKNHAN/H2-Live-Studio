#pragma once

#include <JuceHeader.h>
#include "Text.h"

struct OverlaySettings
{
    juce::String text { "Chào mừng mọi người đến với buổi live! Thả tim ủng hộ nhé ❤"_vi };
    float fontSize = 48.0f;
    float speed = 120.0f;                                   // pixels per second
    juce::Colour textColour { juce::Colours::yellow };
    juce::Colour outlineColour { juce::Colours::black };
    juce::Colour background { 0xff00ff00 };                 // chroma-key green for OBS
    bool bold = true;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);
};

// A separate window with scrolling text ("chữ chạy"_vi). In OBS / TikTok LIVE Studio add it as a
// Window Capture and apply a Chroma Key filter on the green background.
class OverlayWindow : public juce::DocumentWindow
{
public:
    explicit OverlayWindow (OverlaySettings&);
    void closeButtonPressed() override { setVisible (false); }
    void settingsChanged();

private:
    class Ticker;
    OverlaySettings& settings;
};

// Small editor panel for the overlay settings, shown in the main window.
class OverlayEditor : public juce::Component
{
public:
    OverlayEditor (OverlaySettings&, std::function<void()> onChange, std::function<void()> onShowWindow);
    void resized() override;

private:
    OverlaySettings& settings;
    std::function<void()> changed, showWindow;

    juce::Label title { {}, "Chữ chạy trên live"_vi };
    juce::TextEditor text;
    juce::Slider size, speed;
    juce::Label sizeLabel { {}, "Cỡ chữ"_vi }, speedLabel { {}, "Tốc độ"_vi };
    juce::TextButton colourButton { "Màu chữ"_vi }, showButton { "Mở cửa sổ chữ chạy"_vi };
    juce::Label hint;
};
