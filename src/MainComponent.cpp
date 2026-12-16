#include "MainComponent.h"
#include "Text.h"
#include "YouTubePanel.h"

namespace H2Col
{
    const juce::Colour bg       { 0xff12131a };
    const juce::Colour panel    { 0xff1c1e29 };
    const juce::Colour panel2   { 0xff252838 };
    const juce::Colour text     { 0xffe8e8f0 };
    const juce::Colour dim      { 0xff9a9cb0 };
    const juce::Colour mic      { 0xff2fb36a };
    const juce::Colour fx       { 0xff3b7ff0 };
    const juce::Colour tune     { 0xff9b4dff };
    const juce::Colour rec      { 0xffe23b3b };
    const juce::Colour accent   { 0xffffb020 };
}

//==============================================================================
H2LookAndFeel::H2LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, H2Col::bg);
    setColour (juce::TextButton::buttonColourId, H2Col::panel2);
    setColour (juce::TextButton::textColourOffId, H2Col::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Label::textColourId, H2Col::text);
    setColour (juce::Slider::rotarySliderFillColourId, H2Col::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, H2Col::panel2);
    setColour (juce::Slider::thumbColourId, H2Col::accent);
    setColour (juce::Slider::trackColourId, H2Col::accent);
    setColour (juce::Slider::textBoxTextColourId, H2Col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, H2Col::panel2);
    setColour (juce::ComboBox::textColourId, H2Col::text);
    setColour (juce::ComboBox::outlineColourId, H2Col::panel2);
    setColour (juce::PopupMenu::backgroundColourId, H2Col::panel);
    setColour (juce::TextEditor::backgroundColourId, H2Col::panel2);
    setColour (juce::TextEditor::textColourId, H2Col::text);
    setColour (juce::TextEditor::outlineColourId, H2Col::panel2);
    setColour (juce::ListBox::backgroundColourId, H2Col::panel);
    setColour (juce::TabbedComponent::backgroundColourId, H2Col::panel);
    setColour (juce::TabbedComponent::outlineColourId, H2Col::panel);
    setColour (juce::TabbedButtonBar::tabOutlineColourId, H2Col::panel);
    setColour (juce::ToggleButton::textColourId, H2Col::text);
    setColour (juce::ToggleButton::tickColourId, H2Col::accent);
}

void H2LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                      float start, float end, juce::Slider& s)
{
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto centre = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float line = juce::jmax (3.0f, radius * 0.16f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius - line, radius - line, 0.0f, start, end, true);
    g.setColour (s.findColour (juce::Slider::rotarySliderOutlineColourId));
    g.strokePath (track, juce::PathStrokeType (line, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, radius - line, radius - line, 0.0f, start, angle, true);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (value, juce::PathStrokeType (line, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const juce::Point<float> tip (centre.x + (radius - line * 2.2f) * std::sin (angle),
                                  centre.y - (radius - line * 2.2f) * std::cos (angle));
    g.setColour (H2Col::text);
    g.drawLine ({ centre, tip }, 2.0f);
}

//==============================================================================
Knob::Knob (const juce::String& name, std::atomic<float>& target, double min, double max, double step,
            const juce::String& suffix, double defaultValue)
    : value (target)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    slider.setRange (min, max, step);
    slider.setTextValueSuffix (suffix);
    slider.setDoubleClickReturnValue (true, defaultValue);
    slider.setValue (target.load(), juce::dontSendNotification);
    slider.onValueChange = [this] { value.store ((float) slider.getValue()); };
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (18));
    slider.setBounds (r);
}

void Knob::refresh() { slider.setValue (value.load(), juce::dontSendNotification); }

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r, 3.0f);

    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    auto fill = r.withTrimmedTop (r.getHeight() * (1.0f - frac));
    const auto colour = db > -3.0f ? H2Col::rec : (db > -12.0f ? H2Col::accent : H2Col::mic);
    g.setColour (colour);
    g.fillRoundedRectangle (fill, 3.0f);
}

//==============================================================================
class MainComponent::MusicTab : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    MusicTab (MainComponent& o) : owner (o)
    {
        list.setModel (this);
        list.setRowHeight (24);
        addAndMakeVisible (list);

        for (auto* b : { &addButton, &removeButton, &prevButton, &playButton, &stopButton, &nextButton })
            addAndMakeVisible (b);

        addButton.onClick = [this] { owner.addMusicFiles(); };
        removeButton.onClick = [this]
        {
            const int row = list.getSelectedRow();
            if (juce::isPositiveAndBelow (row, owner.playlist.size()))
            {
                owner.playlist.remove (row);
                if (owner.playingIndex == row) owner.playingIndex = -1;
                else if (owner.playingIndex > row) --owner.playingIndex;
                list.updateContent();
            }
        };
        playButton.onClick = [this]
        {
            auto& m = owner.engine.getMusic();
            if (m.getCurrentFile() == juce::File() && owner.playlist.size() > 0)
                owner.playIndex (juce::jmax (0, list.getSelectedRow()));
            else
                m.togglePlay();
        };
        stopButton.onClick = [this] { owner.engine.getMusic().stop(); };
        prevButton.onClick = [this] { owner.playIndex (owner.playingIndex - 1); };
        nextButton.onClick = [this] { owner.playIndex (owner.playingIndex + 1); };

        seek.setSliderStyle (juce::Slider::LinearHorizontal);
        seek.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        seek.setRange (0.0, 1.0);
        seek.onDragEnd = [this] { owner.engine.getMusic().seek (seek.getValue()); };
        addAndMakeVisible (seek);

        time.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (time);
        nowPlaying.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        addAndMakeVisible (nowPlaying);

        startTimerHz (10);
    }

    void refresh() { list.updateContent(); list.repaint(); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6);
        auto bottom = r.removeFromBottom (92);
        nowPlaying.setBounds (bottom.removeFromTop (22));
        auto seekRow = bottom.removeFromTop (26);
        time.setBounds (seekRow.removeFromRight (110));
        seek.setBounds (seekRow);
        bottom.removeFromTop (4);
        auto buttons = bottom.removeFromTop (34);
        const int w = buttons.getWidth() / 6;
        for (auto* b : { &addButton, &removeButton, &prevButton, &playButton, &stopButton, &nextButton })
            b->setBounds (buttons.removeFromLeft (w).reduced (2, 0));
        list.setBounds (r);
    }

private:
    int getNumRows() override { return owner.playlist.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (selected) g.fillAll (H2Col::panel2);
        const bool playing = row == owner.playingIndex;
        g.setColour (playing ? H2Col::accent : H2Col::text);
        g.setFont (juce::FontOptions (14.0f, playing ? juce::Font::bold : juce::Font::plain));
        g.drawText ((playing ? "> " : "   ") + juce::File (owner.playlist[row]).getFileNameWithoutExtension(),
                    6, 0, w - 12, h, juce::Justification::centredLeft, true);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { owner.playIndex (row); }

    void timerCallback() override
    {
        auto& m = owner.engine.getMusic();
        const double len = m.getLengthSeconds();
        const double pos = m.getPositionSeconds();
        if (len > 0 && ! seek.isMouseButtonDown())
        {
            seek.setRange (0.0, len, 0.0);
            seek.setValue (pos, juce::dontSendNotification);
        }
        auto fmt = [] (double s) { const int t = (int) s; return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2); };
        time.setText (m.isLiveMode() ? juce::String ("YouTube") : fmt (pos) + " / " + fmt (len), juce::dontSendNotification);
        playButton.setButtonText (m.isPlaying() ? "Tạm dừng"_vi : "Phát"_vi);
        nowPlaying.setText (m.isLiveMode() ? juce::String ("Đang dùng tiếng YouTube"_vi)
                                           : m.getCurrentFile().getFileNameWithoutExtension(), juce::dontSendNotification);
    }

    MainComponent& owner;
    juce::ListBox list;
    juce::TextButton addButton { "+ Thêm bài"_vi }, removeButton { "Xoá"_vi }, prevButton { "|<" },
                     playButton { "Phát"_vi }, stopButton { "Dừng"_vi }, nextButton { ">|" };
    juce::Slider seek;
    juce::Label time, nowPlaying;
};

//==============================================================================
MainComponent::MainComponent()
{
    setLookAndFeel (&lnf);

    juce::PropertiesFile::Options opts;
    opts.applicationName = "H2 Live Studio";
    opts.filenameSuffix = ".settings";
    opts.folderName = "H2 Live Studio";
    opts.osxLibrarySubFolder = "Application Support";
    appProps.setStorageParameters (opts);

    std::unique_ptr<juce::XmlElement> deviceXml;
    if (auto* props = appProps.getUserSettings())
        deviceXml = props->getXmlValue ("audioDevice");
    engine.initialise (deviceXml.get());

    // ---- header
    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, H2Col::accent);
    addAndMakeVisible (title);
    statusLabel.setFont (juce::FontOptions (13.0f));
    statusLabel.setColour (juce::Label::textColourId, H2Col::dim);
    addAndMakeVisible (statusLabel);

    audioButton.onClick = [this] { showAudioSettings(); };
    scanButton.onClick = [this]
    {
        scanButton.setEnabled (false);
        engine.getPluginRack().scanAsync ([this] { scanButton.setEnabled (true); refreshPluginRows(); });
    };
    recordButton.setClickingTogglesState (true);
    recordButton.setColour (juce::TextButton::buttonOnColourId, H2Col::rec);
    recordButton.onClick = [this]
    {
        if (recordButton.getToggleState())
        {
            if (! engine.startRecording())
                recordButton.setToggleState (false, juce::dontSendNotification);
        }
        else
        {
            const auto f = engine.getRecorder().getFile();
            engine.stopRecording();
            if (f.existsAsFile()) f.revealToUser();
        }
    };
    for (auto* b : { &audioButton, &scanButton, &recordButton })
        addAndMakeVisible (b);

    for (auto* m : { &micMeter, &outMeterL, &outMeterR })
        addAndMakeVisible (m);
    for (auto* l : { &micMeterLabel, &outMeterLabel })
    {
        l->setFont (juce::FontOptions (11.0f));
        l->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    }
    clipLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    clipLabel.setColour (juce::Label::textColourId, H2Col::rec);
    addAndMakeVisible (clipLabel);

    // ---- toggles
    auto setupToggle = [this] (juce::TextButton& b, juce::Colour c)
    {
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonOnColourId, c);
        b.setColour (juce::TextButton::buttonColourId, c.withMultipliedBrightness (0.35f));
        addAndMakeVisible (b);
    };
    setupToggle (micButton, H2Col::mic);
    setupToggle (fxButton, H2Col::fx);
    setupToggle (tuneButton, H2Col::tune);
    micButton.onClick = [this] { engine.getMixParams().micOn = micButton.getToggleState(); };
    fxButton.onClick = [this] { engine.getVoiceParams().fxOn = fxButton.getToggleState(); };
    tuneButton.onClick = [this] { engine.getVoiceParams().pluginsOn = tuneButton.getToggleState(); };

    for (int i = 0; i < SfxBank::numPads; ++i)
    {
        auto& b = padButtons[(size_t) i];
        b.setColour (juce::TextButton::buttonColourId, H2Col::panel2);
        b.onClick = [this, i]
        {
            const bool assign = juce::ModifierKeys::getCurrentModifiers().isPopupMenu()
                                || engine.getSfx().getPadFile (i) == juce::File();
            padClicked (i, assign);
        };
        addAndMakeVisible (b);
    }

    // ---- voice knobs
    auto& vp = engine.getVoiceParams();
    voiceTitle.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    addAndMakeVisible (voiceTitle);

    knobs.add (new Knob ("Mic gain", vp.inputGainDb, -12.0, 24.0, 0.5, " dB", 0.0));
    knobs.add (new Knob ("Lọc ồn"_vi, vp.gateThresholdDb, -80.0, -20.0, 1.0, " dB", -55.0));
    knobs.add (new Knob ("Cắt trầm"_vi, vp.lowCutHz, 20.0, 300.0, 1.0, " Hz", 90.0));
    knobs.add (new Knob ("Trầm"_vi, vp.lowDb, -12.0, 12.0, 0.5, " dB", 0.0));
    knobs.add (new Knob ("Trung", vp.midDb, -12.0, 12.0, 0.5, " dB", 0.0));
    knobs.add (new Knob ("Cao", vp.highDb, -12.0, 12.0, 0.5, " dB", 0.0));
    knobs.add (new Knob ("Nén giọng"_vi, vp.compAmount, 0.0, 100.0, 1.0, " %", 40.0));
    knobs.add (new Knob ("Vang", vp.reverbAmount, 0.0, 100.0, 1.0, " %", 30.0));
    knobs.add (new Knob ("Độ rộng vang"_vi, vp.reverbSize, 0.0, 100.0, 1.0, " %", 55.0));
    knobs.add (new Knob ("Echo", vp.echoAmount, 0.0, 100.0, 1.0, " %", 15.0));
    knobs.add (new Knob ("Thời gian echo"_vi, vp.echoTimeMs, 60.0, 800.0, 5.0, " ms", 260.0));
    knobs.add (new Knob ("Lặp echo"_vi, vp.echoFeedback, 0.0, 90.0, 1.0, " %", 35.0));
    knobs.add (new Knob ("Âm lượng giọng"_vi, vp.voiceGainDb, -24.0, 12.0, 0.5, " dB", 0.0));

    auto& mp = engine.getMixParams();
    musicKnob = knobs.add (new Knob ("Âm lượng nhạc"_vi, mp.musicGainDb, -60.0, 6.0, 0.5, " dB", -6.0));
    sfxKnob = knobs.add (new Knob ("Hiệu ứng"_vi, mp.sfxGainDb, -60.0, 6.0, 0.5, " dB", -6.0));
    masterKnob = knobs.add (new Knob ("Tổng"_vi, mp.masterGainDb, -30.0, 6.0, 0.5, " dB", 0.0));
    for (auto* k : knobs)
        addAndMakeVisible (k);

    micChannelBox.onChange = [this] { engine.getMixParams().micChannel = micChannelBox.getSelectedItemIndex(); };
    addAndMakeVisible (micChannelBox);

    // ---- plugin rack
    rackTitle.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    addAndMakeVisible (rackTitle);
    autoSetupButton.onClick = [this] { autoSetupFreePlugins(); };
    addAndMakeVisible (autoSetupButton);

    scaleBox.addItem ("Tự dò tone bài hát"_vi, 1);
    scaleBox.addItem ("Không giới hạn (12 nốt)"_vi, 2);
    scaleBox.addSeparator();
    for (int k = 0; k < 24; ++k)
        scaleBox.addItem ("Tone "_vi + KeyDetector::keyName (k), 10 + k);
    scaleBox.setSelectedId (1, juce::dontSendNotification);
    scaleBox.onChange = [this] { updateScale(); };
    addAndMakeVisible (scaleBox);
    scaleInfo.setFont (juce::FontOptions (13.0f));
    scaleInfo.setColour (juce::Label::textColourId, H2Col::dim);
    addAndMakeVisible (scaleInfo);

    for (int i = 0; i < PluginRack::numSlots; ++i)
    {
        auto& row = pluginRows[(size_t) i];
        row.name.onClick = [this, i] { choosePluginForSlot (i); };
        row.open.onClick = [this, i] { engine.getPluginRack().showEditor (i); };
        row.bypass.setClickingTogglesState (true);
        row.bypass.setColour (juce::TextButton::buttonOnColourId, H2Col::mic);
        row.bypass.onClick = [this, i] { engine.getPluginRack().setBypassed (i, ! pluginRows[(size_t) i].bypass.getToggleState()); };
        row.remove.onClick = [this, i] { engine.getPluginRack().clearSlot (i); };
        for (auto* b : { &row.name, &row.open, &row.bypass, &row.remove })
            addAndMakeVisible (b);
    }
    engine.getPluginRack().onChange = [this] { refreshPluginRows(); };

    // ---- tabs
    musicTab = std::make_unique<MusicTab> (*this);
    tabs.addTab ("Nhạc beat"_vi, H2Col::panel, musicTab.get(), false);
    youTubePanel = new YouTubePanel (engine);
    tabs.addTab ("YouTube", H2Col::panel, youTubePanel, true);
    tabs.addTab ("Chữ chạy"_vi, H2Col::panel,
                 new OverlayEditor (overlaySettings,
                                    [this] { if (overlayWindow) overlayWindow->settingsChanged(); },
                                    [this]
                                    {
                                        if (overlayWindow == nullptr)
                                            overlayWindow = std::make_unique<OverlayWindow> (overlaySettings);
                                        overlayWindow->setVisible (true);
                                        overlayWindow->toFront (true);
                                    }),
                 true);
    tabs.setTabBarDepth (32);
    addAndMakeVisible (tabs);

    // ---- bottom
    toneLabel.setJustificationType (juce::Justification::centred);
    toneValue.setJustificationType (juce::Justification::centred);
    toneValue.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    toneDown.onClick = [this] { engine.getMusic().setSemitones (engine.getMusic().getSemitones() - 1); };
    toneUp.onClick = [this] { engine.getMusic().setSemitones (engine.getMusic().getSemitones() + 1); };
    for (auto* c : std::initializer_list<juce::Component*> { &toneLabel, &toneValue, &toneDown, &toneUp, &limiterToggle })
        addAndMakeVisible (c);
    limiterToggle.onClick = [this] { engine.getMixParams().limiterOn = limiterToggle.getToggleState(); };

    engine.getMusic().onTrackFinished = [this] { playIndex (playingIndex + 1); };

    loadSettings();
    refreshPluginRows();
    updateToggleButtons();

    setWantsKeyboardFocus (true);
    setSize (1360, 820);
    startTimerHz (20);
}

MainComponent::~MainComponent()
{
    saveSettings();
    engine.getPluginRack().onChange = nullptr;
    engine.getPluginRack().closeAllEditors();
    overlayWindow.reset();
    tabs.clearTabs();
    setLookAndFeel (nullptr);
}

//==============================================================================
void MainComponent::loadSettings()
{
    auto* props = appProps.getUserSettings();
    if (props == nullptr)
        return;

    if (auto xml = props->getXmlValue ("voice"))
        engine.getVoiceParams().fromValueTree (juce::ValueTree::fromXml (*xml));
    if (auto xml = props->getXmlValue ("overlay"))
        overlaySettings.fromValueTree (juce::ValueTree::fromXml (*xml));
    if (auto xml = props->getXmlValue ("sfx"))
        engine.getSfx().fromValueTree (juce::ValueTree::fromXml (*xml));
    if (auto xml = props->getXmlValue ("plugins"))
        engine.getPluginRack().fromValueTree (juce::ValueTree::fromXml (*xml));

    auto& mp = engine.getMixParams();
    mp.musicGainDb = (float) props->getDoubleValue ("musicGainDb", -6.0);
    mp.sfxGainDb = (float) props->getDoubleValue ("sfxGainDb", -6.0);
    mp.masterGainDb = (float) props->getDoubleValue ("masterGainDb", 0.0);
    mp.micChannel = props->getIntValue ("micChannel", 0);
    mp.limiterOn = props->getBoolValue ("limiterOn", true);
    scaleBox.setSelectedId (props->getIntValue ("scaleMode", 1), juce::dontSendNotification);

    playlist.addLines (props->getValue ("playlist"));
    playlist.removeEmptyStrings();
    if (youTubePanel != nullptr)
        youTubePanel->setCaptureDevice (props->getValue ("captureDevice"));

    for (auto* k : knobs) k->refresh();
    micChannelKey.clear();
    refreshMicChannels();
    limiterToggle.setToggleState (mp.limiterOn.load(), juce::dontSendNotification);
    if (musicTab) musicTab->refresh();
}

void MainComponent::saveSettings()
{
    auto* props = appProps.getUserSettings();
    if (props == nullptr)
        return;

    if (auto xml = engine.getDeviceManager().createStateXml())
        props->setValue ("audioDevice", xml.get());
    if (auto xml = engine.getVoiceParams().toValueTree().createXml())
        props->setValue ("voice", xml.get());
    if (auto xml = overlaySettings.toValueTree().createXml())
        props->setValue ("overlay", xml.get());
    if (auto xml = engine.getSfx().toValueTree().createXml())
        props->setValue ("sfx", xml.get());
    if (auto xml = engine.getPluginRack().toValueTree().createXml())
        props->setValue ("plugins", xml.get());

    auto& mp = engine.getMixParams();
    props->setValue ("musicGainDb", (double) mp.musicGainDb.load());
    props->setValue ("sfxGainDb", (double) mp.sfxGainDb.load());
    props->setValue ("masterGainDb", (double) mp.masterGainDb.load());
    props->setValue ("micChannel", mp.micChannel.load());
    props->setValue ("limiterOn", mp.limiterOn.load());
    props->setValue ("scaleMode", scaleBox.getSelectedId());
    props->setValue ("playlist", playlist.joinIntoString ("\n"));
    if (youTubePanel != nullptr)
        props->setValue ("captureDevice", youTubePanel->getCaptureDevice());
    props->saveIfNeeded();
}

//==============================================================================
void MainComponent::showAudioSettings()
{
    auto* selector = new juce::AudioDeviceSelectorComponent (engine.getDeviceManager(), 1, 2, 2, 2, false, false, true, false);
    selector->setSize (560, 460);

    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (selector);
    o.dialogTitle = "Cài đặt âm thanh (chọn ASIO để có độ trễ thấp nhất)"_vi;
    o.dialogBackgroundColour = H2Col::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}

void MainComponent::refreshPluginRows()
{
    auto& rack = engine.getPluginRack();
    for (int i = 0; i < PluginRack::numSlots; ++i)
    {
        auto& row = pluginRows[(size_t) i];
        const auto name = rack.getSlotName (i);
        const bool loaded = name.isNotEmpty();
        row.name.setButtonText (loaded ? juce::String (i + 1) + ". " + name : juce::String (i + 1) + ". (trống - bấm để chọn plugin)"_vi);
        row.open.setEnabled (loaded);
        row.bypass.setEnabled (loaded);
        row.remove.setEnabled (loaded);
        row.bypass.setToggleState (loaded && ! rack.isBypassed (i), juce::dontSendNotification);
        row.bypass.setButtonText (loaded && ! rack.isBypassed (i) ? "Bật"_vi : "Tắt"_vi);
    }
}

void MainComponent::choosePluginForSlot (int slot)
{
    auto& rack = engine.getPluginRack();
    auto types = rack.getKnownPlugins().getTypes();

    juce::PopupMenu m;
    if (types.isEmpty())
    {
        m.addItem (-1, "Chưa có plugin nào: bấm \"Quét plugin\" ở trên trước"_vi, false);
    }
    else
    {
        std::sort (types.begin(), types.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        for (int i = 0; i < types.size(); ++i)
            if (! types.getReference (i).isInstrument)
                m.addItem (i + 1, types.getReference (i).name + "   (" + types.getReference (i).manufacturerName + ")");
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&pluginRows[(size_t) slot].name),
                     [this, slot, types] (int r)
    {
        if (r <= 0) return;
        juce::String err;
        if (! engine.getPluginRack().loadPlugin (slot, types.getReference (r - 1), err))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Không nạp được plugin"_vi, err);
        else
            engine.getPluginRack().showEditor (slot);
    });
}

void MainComponent::autoSetupFreePlugins()
{
    auto& rack = engine.getPluginRack();
    auto types = rack.getKnownPlugins().getTypes();

    // Suggested free vocal chain, in order.
    const char* wanted[] = { "Graillon", "Nova", "Kotelnikov" };
    juce::StringArray loaded, missing;

    int slot = 0;
    for (auto* w : wanted)
    {
        const juce::PluginDescription* found = nullptr;
        for (auto& t : types)
            if (t.name.containsIgnoreCase (w) && ! t.isInstrument && (found == nullptr || t.pluginFormatName == "VST3"))
                found = &t;

        if (found == nullptr) { missing.add (w); continue; }

        juce::String err;
        if (rack.loadPlugin (slot, *found, err)) { loaded.add (found->name); ++slot; }
        else missing.add (juce::String (w) + " (" + err + ")");
    }

    juce::String msg;
    if (loaded.size() > 0)
        msg << "Đã cài: "_vi << loaded.joinIntoString (", ") << "\n\n";
    if (missing.size() > 0)
        msg << "Chưa tìm thấy: "_vi << missing.joinIntoString (", ")
            << "\nHãy cài các plugin miễn phí này (Graillon 3 Free của Auburn Sounds, TDR Nova và TDR Kotelnikov "_vi
               "của Tokyo Dawn Records) vào thư mục C:\\Program Files\\Common Files\\VST3, rồi bấm \"Quét plugin\"."_vi;
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Plugin miễn phí"_vi, msg);
}

void MainComponent::updateToggleButtons()
{
    micButton.setToggleState (engine.getMixParams().micOn.load(), juce::dontSendNotification);
    fxButton.setToggleState (engine.getVoiceParams().fxOn.load(), juce::dontSendNotification);
    tuneButton.setToggleState (engine.getVoiceParams().pluginsOn.load(), juce::dontSendNotification);

    for (int i = 0; i < SfxBank::numPads; ++i)
    {
        const auto name = engine.getSfx().getPadName (i);
        padButtons[(size_t) i].setButtonText ((name.isNotEmpty() ? name : juce::String ("+ Gán tiếng"_vi))
                                              + "  [" + juce::String (i + 4) + "]");
    }
}

void MainComponent::padClicked (int pad, bool assign)
{
    auto& sfx = engine.getSfx();
    if (! assign)
    {
        sfx.trigger (pad);
        return;
    }

    juce::PopupMenu m;
    m.addItem (1, "Chọn file âm thanh..."_vi);
    m.addItem (2, "Phát thử"_vi, sfx.getPadFile (pad) != juce::File());
    m.addItem (3, "Xoá"_vi, sfx.getPadFile (pad) != juce::File());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&padButtons[(size_t) pad]), [this, pad] (int r)
    {
        auto& s = engine.getSfx();
        if (r == 2) s.trigger (pad);
        if (r == 3) { s.clear (pad); updateToggleButtons(); }
        if (r == 1)
        {
            auto chooser = std::make_shared<juce::FileChooser> ("Chọn tiếng hiệu ứng"_vi, juce::File(), "*.wav;*.mp3;*.flac;*.ogg;*.aif");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, pad, chooser] (const juce::FileChooser& fc)
            {
                if (fc.getResult().existsAsFile())
                    engine.getSfx().assign (pad, fc.getResult());
                updateToggleButtons();
            });
        }
    });
}

void MainComponent::addMusicFiles()
{
    auto chooser = std::make_shared<juce::FileChooser> ("Thêm bài hát / beat"_vi, juce::File(),
                                                        engine.getMusic().getFormatManager().getWildcardForAllFormats() + ";*.mp4;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this, chooser] (const juce::FileChooser& fc)
    {
        for (auto& f : fc.getResults())
            playlist.addIfNotAlreadyThere (f.getFullPathName());
        if (musicTab) musicTab->refresh();
    });
}

void MainComponent::playIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, playlist.size()))
        return;

    auto& m = engine.getMusic();
    if (m.isLiveMode())
        return; // YouTube capture is active; the user turns it off in the YouTube tab first

    if (m.load (juce::File (playlist[index])))
    {
        engine.getKeyDetector().reset();
        playingIndex = index;
        m.play();
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Không mở được file"_vi,
                                                playlist[index]);
    }
    if (musicTab) musicTab->refresh();
}

//==============================================================================
bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (dynamic_cast<juce::TextEditor*> (getCurrentlyFocusedComponent()) != nullptr)
        return false;

    const auto c = key.getTextCharacter();
    if (c == '1') { micButton.triggerClick(); return true; }
    if (c == '2') { fxButton.triggerClick(); return true; }
    if (c == '3') { tuneButton.triggerClick(); return true; }
    if (c >= '4' && c <= '9') { engine.getSfx().trigger (c - '4'); return true; }
    if (c == '[') { toneDown.triggerClick(); return true; }
    if (c == ']') { toneUp.triggerClick(); return true; }
    if (key == juce::KeyPress::spaceKey) { engine.getMusic().togglePlay(); return true; }
    if (key == juce::KeyPress::escapeKey) { engine.getSfx().stopAll(); return true; }
    return false;
}

void MainComponent::refreshMicChannels()
{
    juce::StringArray names;
    if (auto* dev = engine.getDeviceManager().getCurrentAudioDevice())
    {
        const auto all = dev->getInputChannelNames();
        const auto active = dev->getActiveInputChannels();
        for (int i = 0; i < all.size(); ++i)
            if (active[i])
                names.add (all[i]);
    }

    const auto key = names.joinIntoString ("|");
    if (key == micChannelKey)
        return;
    micChannelKey = key;

    micChannelBox.clear (juce::dontSendNotification);
    for (int i = 0; i < names.size(); ++i)
        micChannelBox.addItem ("Mic: "_vi + names[i], i + 1);
    if (names.isEmpty())
        micChannelBox.setTextWhenNothingSelected ("Chưa có đầu vào"_vi);

    const int current = engine.getMixParams().micChannel.load();
    micChannelBox.setSelectedItemIndex (juce::jlimit (0, juce::jmax (0, names.size() - 1), current), juce::dontSendNotification);
}

void MainComponent::updateScale()
{
    const int id = scaleBox.getSelectedId();
    int key = -1;
    juce::String source;

    if (id == 1)
    {
        key = engine.getKeyDetector().getKey(); // measured on the music after the tone change
        source = key < 0 ? juce::String ("đang nghe nhạc để dò tone..."_vi) : juce::String ("tự dò"_vi);
    }
    else if (id >= 10)
    {
        // chosen by hand = the song's original key; follow the tone +/- shift
        const int base = id - 10;
        const int st = engine.getMusic().getSemitones();
        key = (base / 12) * 12 + (((base % 12) + st) % 12 + 12) % 12;
        source = st != 0 ? "chọn tay, đã cộng tone "_vi + juce::String (st) : juce::String ("chọn tay"_vi);
    }

    const auto mask = id == 2 ? (juce::uint16) 0x0fff : KeyDetector::scaleMask (key);
    if (mask != appliedScaleMask)
    {
        appliedScaleMask = mask;
        engine.getPluginRack().setScaleMask (mask);
    }

    juce::String info;
    if (id == 2)
        info = "Tune kéo về nốt gần nhất (cả 12 nốt)"_vi;
    else if (key < 0)
        info = source + " (tạm dùng cả 12 nốt)"_vi;
    else
        info = "Tone "_vi + KeyDetector::keyName (key) + " (" + source + "): " + KeyDetector::maskToNoteNames (mask);

    const auto routing = engine.getPluginRack().describeScaleRouting (0);
    if (routing.isNotEmpty())
        info << "  |  gửi cho plugin 1 qua: "_vi << routing;
    scaleInfo.setText (info, juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    refreshMicChannels();
    updateScale();

    micMeter.setLevel (engine.getMicLevel());
    outMeterL.setLevel (engine.getOutLevelL());
    outMeterR.setLevel (engine.getOutLevelR());

    if (engine.wasClipping())
        clipLabel.setText ("QUÁ TO"_vi, juce::dontSendNotification);
    else if (getTimerInterval() > 0 && (++autosaveCounter % 20) == 0)
        clipLabel.setText ({}, juce::dontSendNotification);

    juce::String status;
    if (auto* dev = engine.getDeviceManager().getCurrentAudioDevice())
    {
        status << dev->getTypeName() << ": " << dev->getName()
               << "   |   " << juce::String (dev->getCurrentSampleRate() / 1000.0, 1) << " kHz"
               << "   |   buffer " << dev->getCurrentBufferSizeSamples()
               << "   |   trễ ~"_vi << juce::String (engine.getLatencyMs(), 1) << " ms"
               << "   |   CPU " << juce::String (juce::roundToInt (engine.getDeviceManager().getCpuUsage() * 100.0)) << "%";
        if (dev->getTypeName() != "ASIO")
            status << "   (nên chọn ASIO)"_vi;
    }
    else
    {
        status = "Chưa mở được card âm thanh - bấm \"Cài đặt âm thanh\""_vi;
    }
    if (engine.getPluginRack().isScanning())
        status = engine.getPluginRack().getScanStatus();
    if (engine.getRecorder().isRecording())
        recordButton.setButtonText ("Đang ghi "_vi + juce::String ((int) engine.getRecorder().getSeconds()) + "s");
    else
        recordButton.setButtonText ("Ghi âm"_vi);
    statusLabel.setText (status, juce::dontSendNotification);

    const int st = engine.getMusic().getSemitones();
    toneValue.setText ((st > 0 ? "+" : "") + juce::String (st), juce::dontSendNotification);

    if (++autosaveCounter >= 20 * 60) // every minute
    {
        autosaveCounter = 0;
        saveSettings();
    }
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (H2Col::bg);
    auto r = getLocalBounds().reduced (8);
    r.removeFromTop (54 + 6 + 56 + 8);
    auto left = r.removeFromLeft (r.getWidth() * 52 / 100);
    g.setColour (H2Col::panel);
    g.fillRoundedRectangle (left.reduced (0, 0).withTrimmedBottom (100).toFloat(), 8.0f);
    g.fillRoundedRectangle (getLocalBounds().reduced (8).removeFromBottom (92).toFloat(), 8.0f);
}

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced (8);

    // header
    auto header = r.removeFromTop (54);
    title.setBounds (header.removeFromLeft (200));
    auto meters = header.removeFromRight (90);
    {
        auto m = meters.reduced (2);
        auto labels = m.removeFromBottom (14);
        micMeterLabel.setBounds (labels.removeFromLeft (30));
        outMeterLabel.setBounds (labels.removeFromLeft (60));
        micMeter.setBounds (m.removeFromLeft (24));
        m.removeFromLeft (10);
        outMeterL.setBounds (m.removeFromLeft (20));
        m.removeFromLeft (4);
        outMeterR.setBounds (m.removeFromLeft (20));
    }
    clipLabel.setBounds (header.removeFromRight (70));
    for (auto* b : { &recordButton, &scanButton, &audioButton })
    {
        b->setBounds (header.removeFromRight (140).reduced (4, 10));
    }
    statusLabel.setBounds (header);

    r.removeFromTop (6);

    // toggles + pads
    auto toggles = r.removeFromTop (56);
    const int big = juce::jmin (170, toggles.getWidth() / 9);
    for (auto* b : { &micButton, &fxButton, &tuneButton })
        b->setBounds (toggles.removeFromLeft (big).reduced (3));
    toggles.removeFromLeft (10);
    const int padW = toggles.getWidth() / SfxBank::numPads;
    for (auto& b : padButtons)
        b.setBounds (toggles.removeFromLeft (padW).reduced (3));

    r.removeFromTop (8);

    // bottom bar
    auto bottom = r.removeFromBottom (92).reduced (8, 4);
    musicKnob->setBounds (bottom.removeFromLeft (90));
    {
        auto tone = bottom.removeFromLeft (150);
        toneLabel.setBounds (tone.removeFromTop (18));
        toneDown.setBounds (tone.removeFromLeft (40).reduced (2, 8));
        toneUp.setBounds (tone.removeFromRight (40).reduced (2, 8));
        toneValue.setBounds (tone);
    }
    sfxKnob->setBounds (bottom.removeFromLeft (90));
    masterKnob->setBounds (bottom.removeFromLeft (90));
    bottom.removeFromLeft (10);
    limiterToggle.setBounds (bottom.removeFromLeft (160).reduced (0, 28));
    micChannelBox.setBounds (bottom.removeFromLeft (150).reduced (0, 28));

    r.removeFromBottom (8);

    // left: voice + plugin rack
    auto left = r.removeFromLeft (r.getWidth() * 52 / 100).reduced (10, 6);
    r.removeFromLeft (8);
    tabs.setBounds (r);

    voiceTitle.setBounds (left.removeFromTop (24));
    auto knobArea = left.removeFromTop (2 * 96);
    const int voiceKnobs = 13;
    const int perRow = 7;
    const int kw = knobArea.getWidth() / perRow;
    for (int i = 0; i < voiceKnobs; ++i)
    {
        const int row = i / perRow, col = i % perRow;
        knobs[i]->setBounds (knobArea.getX() + col * kw, knobArea.getY() + row * 96, kw, 92);
    }

    left.removeFromTop (8);
    auto rackHeader = left.removeFromTop (28);
    autoSetupButton.setBounds (rackHeader.removeFromRight (190).reduced (0, 2));
    rackTitle.setBounds (rackHeader);
    left.removeFromTop (4);
    auto scaleRow = left.removeFromTop (28);
    scaleBox.setBounds (scaleRow.removeFromLeft (210).reduced (0, 2));
    scaleRow.removeFromLeft (8);
    scaleInfo.setBounds (scaleRow);
    left.removeFromTop (4);

    const int rowH = juce::jmin (34, left.getHeight() / PluginRack::numSlots);
    for (auto& row : pluginRows)
    {
        auto line = left.removeFromTop (rowH).reduced (0, 2);
        row.remove.setBounds (line.removeFromRight (34));
        line.removeFromRight (4);
        row.bypass.setBounds (line.removeFromRight (56));
        line.removeFromRight (4);
        row.open.setBounds (line.removeFromRight (56));
        line.removeFromRight (4);
        row.name.setBounds (line);
    }
}
