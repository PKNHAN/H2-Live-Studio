#include "YouTubePanel.h"
#include "Text.h"
#include "AudioEngine.h"

#if JUCE_WEB_BROWSER
namespace
{
    juce::WebBrowserComponent::Options browserOptions()
    {
        auto dataDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                           .getChildFile ("H2 Live Studio").getChildFile ("WebView2");
        dataDir.createDirectory();
        return juce::WebBrowserComponent::Options{}
            .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
            .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder (dataDir))
            .withKeepPageLoadedWhenBrowserIsHidden();
    }
}
#endif

YouTubePanel::YouTubePanel (AudioEngine& e) : engine (e)
{
    searchBox.setTextToShowWhenEmpty ("Tên bài hát... (tự thêm chữ karaoke)"_vi, juce::Colours::grey);
    searchBox.onReturnKey = [this] { search(); };
    addAndMakeVisible (searchBox);

    searchButton.onClick = [this] { search(); };
    addAndMakeVisible (searchButton);

   #if JUCE_WEB_BROWSER
    auto web = std::make_unique<juce::WebBrowserComponent> (browserOptions());
    auto* webPtr = web.get();
    homeButton.onClick = [webPtr] { webPtr->goToURL ("https://www.youtube.com"); };
    backButton.onClick = [webPtr] { webPtr->goBack(); };
    web->goToURL ("https://www.youtube.com");
    browser = std::move (web);
    addAndMakeVisible (*browser);
   #else
    noBrowser.setText ("Trình duyệt YouTube chỉ có trên bản Windows."_vi, juce::dontSendNotification);
    noBrowser.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (noBrowser);
   #endif
    addAndMakeVisible (homeButton);
    addAndMakeVisible (backButton);

    deviceBox.setTextWhenNothingSelected ("Chọn loa Windows để thu (nên dùng CABLE Input)"_vi);
    addAndMakeVisible (deviceBox);
    refreshDevices();

    captureButton.setClickingTogglesState (true);
    captureButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd23c3c));
    captureButton.onClick = [this] { toggleCapture(); };
    addAndMakeVisible (captureButton);

    status.setFont (juce::FontOptions (12.0f));
    status.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    status.setText ("Cách dùng: cài VB-Audio Virtual Cable, đặt \"CABLE Input\" làm loa mặc định của Windows, "_vi
                    "chọn nó ở ô bên trên rồi bấm nút đỏ. Tiếng YouTube sẽ đi qua phần mềm (đổi tone được)."_vi,
                    juce::dontSendNotification);
    addAndMakeVisible (status);

    startTimerHz (15);
}

YouTubePanel::~YouTubePanel()
{
    if (engine.getMusic().isLiveMode())
        engine.getMusic().setLiveSource (nullptr);
    engine.getLoopback().stop();
}

void YouTubePanel::refreshDevices()
{
    const auto current = deviceBox.getText();
    deviceBox.clear (juce::dontSendNotification);
    auto names = LoopbackCapture::getPlaybackDeviceNames();
    int id = 1;
    deviceBox.addItem ("Loa mặc định của Windows"_vi, id++);
    for (auto& n : names)
        deviceBox.addItem (n, id++);

    if (current.isNotEmpty())
        setCaptureDevice (current);
    else
        for (int i = 0; i < deviceBox.getNumItems(); ++i)
            if (deviceBox.getItemText (i).startsWithIgnoreCase ("CABLE Input"))
                deviceBox.setSelectedItemIndex (i, juce::dontSendNotification);
}

void YouTubePanel::setCaptureDevice (const juce::String& name)
{
    for (int i = 0; i < deviceBox.getNumItems(); ++i)
        if (deviceBox.getItemText (i) == name)
            deviceBox.setSelectedItemIndex (i, juce::dontSendNotification);
}

void YouTubePanel::search()
{
    auto q = searchBox.getText().trim();
    if (q.isEmpty())
        return;
    if (! q.containsIgnoreCase ("karaoke") && ! q.containsIgnoreCase ("beat"))
        q << " karaoke";
   #if JUCE_WEB_BROWSER
    if (auto* web = dynamic_cast<juce::WebBrowserComponent*> (browser.get()))
        web->goToURL ("https://www.youtube.com/results?search_query=" + juce::URL::addEscapeChars (q, true));
   #endif
}

void YouTubePanel::toggleCapture()
{
    auto& music = engine.getMusic();
    auto& lb = engine.getLoopback();

    if (captureButton.getToggleState())
    {
        juce::String err;
        const auto name = deviceBox.getSelectedItemIndex() <= 0 ? juce::String() : deviceBox.getText();
        if (lb.start (name, engine.getSampleRate(), err))
        {
            music.pause(); // the file player and YouTube share the music bus
            engine.getKeyDetector().reset();
            music.setLiveSource (&lb);
            status.setText ("Đang thu tiếng từ: "_vi + (name.isEmpty() ? juce::String ("loa mặc định"_vi) : name)
                            + ". Nút Tone và Âm lượng nhạc áp dụng cho YouTube."_vi, juce::dontSendNotification);
        }
        else
        {
            captureButton.setToggleState (false, juce::dontSendNotification);
            status.setText ("Lỗi: "_vi + err, juce::dontSendNotification);
        }
    }
    else
    {
        music.setLiveSource (nullptr);
        lb.stop();
        status.setText ("Đã tắt thu tiếng YouTube."_vi, juce::dontSendNotification);
    }
}

void YouTubePanel::timerCallback()
{
    shownLevel = juce::jmax (engine.getLoopback().getLevel(), shownLevel * 0.8f);
    repaint (captureButton.getBounds().withX (captureButton.getRight() + 4).withWidth (60));
}

void YouTubePanel::paint (juce::Graphics& g)
{
    auto meter = captureButton.getBounds().withX (captureButton.getRight() + 6).withWidth (50).reduced (0, 9).toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (meter, 3.0f);
    g.setColour (juce::Colour (0xff3ddc84));
    g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, shownLevel)), 3.0f);
}

void YouTubePanel::resized()
{
    auto r = getLocalBounds().reduced (6);

    auto top = r.removeFromTop (30);
    backButton.setBounds (top.removeFromLeft (32));
    top.removeFromLeft (4);
    homeButton.setBounds (top.removeFromLeft (80));
    top.removeFromLeft (4);
    searchButton.setBounds (top.removeFromRight (60));
    top.removeFromRight (4);
    searchBox.setBounds (top);

    r.removeFromTop (6);
    auto bottom = r.removeFromBottom (78);
    auto row = bottom.removeFromTop (32);
    deviceBox.setBounds (row.removeFromLeft (juce::jmin (320, row.getWidth() / 2)));
    row.removeFromLeft (6);
    captureButton.setBounds (row.removeFromLeft (juce::jmin (260, row.getWidth() - 60)));
    status.setBounds (bottom);

    r.removeFromBottom (6);
    if (browser != nullptr) browser->setBounds (r);
    noBrowser.setBounds (r);
}
