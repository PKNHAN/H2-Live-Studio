#include "OverlayWindow.h"
#include "Text.h"

juce::ValueTree OverlaySettings::toValueTree() const
{
    juce::ValueTree v ("Overlay");
    v.setProperty ("text", text, nullptr);
    v.setProperty ("fontSize", fontSize, nullptr);
    v.setProperty ("speed", speed, nullptr);
    v.setProperty ("textColour", textColour.toString(), nullptr);
    v.setProperty ("outlineColour", outlineColour.toString(), nullptr);
    v.setProperty ("background", background.toString(), nullptr);
    v.setProperty ("bold", bold, nullptr);
    return v;
}

void OverlaySettings::fromValueTree (const juce::ValueTree& v)
{
    if (! v.hasType ("Overlay"))
        return;
    text = v.getProperty ("text", text);
    fontSize = v.getProperty ("fontSize", fontSize);
    speed = v.getProperty ("speed", speed);
    textColour = juce::Colour::fromString (v.getProperty ("textColour", textColour.toString()).toString());
    outlineColour = juce::Colour::fromString (v.getProperty ("outlineColour", outlineColour.toString()).toString());
    background = juce::Colour::fromString (v.getProperty ("background", background.toString()).toString());
    bold = v.getProperty ("bold", bold);
}

//==============================================================================
class OverlayWindow::Ticker : public juce::Component, private juce::Timer
{
public:
    explicit Ticker (OverlaySettings& s) : settings (s)
    {
        setOpaque (true);
        lastTime = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (settings.background);

        const juce::Font font (juce::FontOptions (settings.fontSize, settings.bold ? juce::Font::bold : juce::Font::plain));
        const auto message = settings.text.replaceCharacters ("\r\n", "  ");

        juce::GlyphArrangement ga;
        ga.addLineOfText (font, message, 0.0f, 0.0f);
        textWidth = ga.getBoundingBox (0, -1, true).getWidth();

        const float y = (float) getHeight() * 0.5f + settings.fontSize * 0.33f;

        juce::Path path;
        juce::GlyphArrangement line;
        line.addLineOfText (font, message, offset, y);
        line.createPath (path);

        g.setColour (settings.outlineColour);
        g.strokePath (path, juce::PathStrokeType (juce::jmax (2.0f, settings.fontSize * 0.08f),
                                                  juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (settings.textColour);
        g.fillPath (path);
    }

private:
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = (float) ((now - lastTime) / 1000.0);
        lastTime = now;

        offset -= settings.speed * dt;
        if (offset < -textWidth)
            offset = (float) getWidth();
        repaint();
    }

    OverlaySettings& settings;
    float offset = 0.0f, textWidth = 0.0f;
    double lastTime = 0.0;
};

OverlayWindow::OverlayWindow (OverlaySettings& s)
    : DocumentWindow ("H2 Chu chay", s.background, DocumentWindow::closeButton | DocumentWindow::minimiseButton),
      settings (s)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new Ticker (settings), false);
    setResizable (true, true);
    centreWithSize (1280, 140);
    setVisible (true);
}

void OverlayWindow::settingsChanged()
{
    setBackgroundColour (settings.background);
    repaint();
}

//==============================================================================
OverlayEditor::OverlayEditor (OverlaySettings& s, std::function<void()> onChange, std::function<void()> onShowWindow)
    : settings (s), changed (std::move (onChange)), showWindow (std::move (onShowWindow))
{
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    addAndMakeVisible (title);

    text.setMultiLine (true);
    text.setReturnKeyStartsNewLine (true);
    text.setText (settings.text, false);
    text.onTextChange = [this] { settings.text = text.getText(); if (changed) changed(); };
    addAndMakeVisible (text);

    for (auto* sl : { &size, &speed })
    {
        sl->setSliderStyle (juce::Slider::LinearHorizontal);
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 20);
        addAndMakeVisible (sl);
    }
    size.setRange (18.0, 140.0, 1.0);
    size.setValue (settings.fontSize, juce::dontSendNotification);
    size.onValueChange = [this] { settings.fontSize = (float) size.getValue(); if (changed) changed(); };

    speed.setRange (20.0, 600.0, 1.0);
    speed.setValue (settings.speed, juce::dontSendNotification);
    speed.onValueChange = [this] { settings.speed = (float) speed.getValue(); if (changed) changed(); };

    addAndMakeVisible (sizeLabel);
    addAndMakeVisible (speedLabel);

    colourButton.onClick = [this]
    {
        juce::PopupMenu m;
        const std::pair<juce::String, juce::Colour> choices[] = {
            { "Vàng"_vi, juce::Colours::yellow }, { "Trắng"_vi, juce::Colours::white }, { "Đỏ"_vi, juce::Colour (0xffff3b3b) },
            { "Hồng"_vi, juce::Colour (0xffff5fd2) }, { "Xanh dương"_vi, juce::Colour (0xff3bb5ff) }, { "Cam", juce::Colour (0xffff9a1f) } };
        int id = 1;
        for (auto& c : choices) m.addItem (id++, c.first);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&colourButton), [this, choices] (int r)
        {
            if (r > 0) { settings.textColour = choices[r - 1].second; if (changed) changed(); }
        });
    };
    addAndMakeVisible (colourButton);

    showButton.onClick = [this] { if (showWindow) showWindow(); };
    addAndMakeVisible (showButton);

    hint.setText ("OBS / TikTok LIVE Studio: thêm nguồn \"Window Capture\" chọn cửa sổ \"H2 Chu chay\", "_vi
                  "rồi thêm bộ lọc \"Chroma Key\" (màu xanh lá) để xoá nền."_vi, juce::dontSendNotification);
    hint.setFont (juce::FontOptions (12.0f));
    hint.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    hint.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (hint);
}

void OverlayEditor::resized()
{
    auto r = getLocalBounds().reduced (8);
    title.setBounds (r.removeFromTop (24));
    text.setBounds (r.removeFromTop (70));
    r.removeFromTop (6);
    auto row = r.removeFromTop (26);
    sizeLabel.setBounds (row.removeFromLeft (60));
    size.setBounds (row);
    row = r.removeFromTop (26);
    speedLabel.setBounds (row.removeFromLeft (60));
    speed.setBounds (row);
    r.removeFromTop (6);
    row = r.removeFromTop (30);
    colourButton.setBounds (row.removeFromLeft (90));
    row.removeFromLeft (8);
    showButton.setBounds (row);
    r.removeFromTop (6);
    hint.setBounds (r);
}
