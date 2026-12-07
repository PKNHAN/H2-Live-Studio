#pragma once

#include <JuceHeader.h>
#include "Text.h"

class AudioEngine;

// Embedded YouTube browser (WebView2 on Windows) plus the switch that pulls its sound
// into the ASIO mix through Windows loopback capture.
class YouTubePanel : public juce::Component, private juce::Timer
{
public:
    explicit YouTubePanel (AudioEngine&);
    ~YouTubePanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    juce::String getCaptureDevice() const { return deviceBox.getText(); }
    void setCaptureDevice (const juce::String&);

private:
    void timerCallback() override;
    void toggleCapture();
    void refreshDevices();
    void search();

    AudioEngine& engine;

    juce::TextEditor searchBox;
    juce::TextButton searchButton { "Tìm"_vi }, homeButton { "YouTube" }, backButton { "<" };
    juce::ComboBox deviceBox;
    juce::TextButton captureButton { "Đưa tiếng YouTube vào phần mềm"_vi };
    juce::Label status;
    float shownLevel = 0.0f;

    std::unique_ptr<juce::Component> browser; // WebBrowserComponent when available
    juce::Label noBrowser;
};
