cmake_minimum_required(VERSION 3.22)

# Link the MSVC runtime statically so the .exe runs without installing VC++ redistributables.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(H2LiveStudio VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# Third-party sources. To build offline, pass -DFETCHCONTENT_SOURCE_DIR_JUCE=... etc.
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.6
    GIT_SHALLOW TRUE)

FetchContent_Declare(rubberband
    GIT_REPOSITORY https://github.com/breakfastquay/rubberband.git
    GIT_TAG v4.0.0
    GIT_SHALLOW TRUE)

# rubberband and the ASIO SDK have no CMakeLists, so MakeAvailable only downloads them.
FetchContent_MakeAvailable(JUCE rubberband)

if(WIN32)
    FetchContent_Declare(asiosdk
        GIT_REPOSITORY https://github.com/jcelerier/asio-2.git
        GIT_TAG main
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(asiosdk)
endif()

juce_add_gui_app(H2LiveStudio
    PRODUCT_NAME "H2 Live Studio"
    COMPANY_NAME "H2"
    BUNDLE_ID "vn.h2.livestudio"
    NEEDS_WEBVIEW2 TRUE
    VERSION ${PROJECT_VERSION})

juce_generate_juce_header(H2LiveStudio)

target_sources(H2LiveStudio PRIVATE
    src/Main.cpp
    src/MainComponent.cpp
    src/AudioEngine.cpp
    src/VoiceChain.cpp
    src/PluginRack.cpp
    src/MusicPlayer.cpp
    src/SfxBank.cpp
    src/Recorder.cpp
    src/OverlayWindow.cpp
    src/LoopbackCapture.cpp
    src/YouTubePanel.cpp
    src/KeyDetector.cpp
    ${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp)

target_include_directories(H2LiveStudio PRIVATE
    src
    ${rubberband_SOURCE_DIR})

target_compile_definitions(H2LiveStudio PRIVATE
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:H2LiveStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:H2LiveStudio,JUCE_VERSION>"
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_PLUGINHOST_LV2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(WIN32)
    target_include_directories(H2LiveStudio PRIVATE ${asiosdk_SOURCE_DIR}/common)
    target_compile_definitions(H2LiveStudio PRIVATE
        JUCE_ASIO=1
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1
        JUCE_USE_WINDOWS_MEDIA_FORMAT=1
        JUCE_WEB_BROWSER=1
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        H2_HAS_LOOPBACK=1
        NOMINMAX=1)
    target_compile_options(H2LiveStudio PRIVATE /utf-8 /bigobj)
    target_link_libraries(H2LiveStudio PRIVATE ole32 mmdevapi)
    # Rubber Band and the ASIO SDK headers are noisy under /W4; keep warnings sane.
    set_source_files_properties(${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp
        PROPERTIES COMPILE_OPTIONS "/W0;/wd4996")
else()
    target_compile_definitions(H2LiveStudio PRIVATE JUCE_WEB_BROWSER=0)
    set_source_files_properties(${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp
        PROPERTIES COMPILE_OPTIONS "-w")
endif()

option(H2_BUILD_TESTS "Build the offline DSP test" OFF)
if(H2_BUILD_TESTS)
    juce_add_console_app(H2EngineTest PRODUCT_NAME "H2EngineTest")
    juce_generate_juce_header(H2EngineTest)
    target_sources(H2EngineTest PRIVATE
        tests/EngineTest.cpp src/KeyDetector.cpp src/VoiceChain.cpp src/PluginRack.cpp src/MusicPlayer.cpp src/SfxBank.cpp
        ${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp)
    target_include_directories(H2EngineTest PRIVATE src ${rubberband_SOURCE_DIR})
    target_compile_definitions(H2EngineTest PRIVATE
        H2_TEST_PLUGIN_PATH="${CMAKE_BINARY_DIR}/H2TestGain_artefacts/Release/VST3/H2TestGain.vst3"
        JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
        JUCE_PLUGINHOST_VST3=1 JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(H2EngineTest PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)

    juce_add_plugin(H2TestGain FORMATS VST3 PRODUCT_NAME "H2TestGain" PLUGIN_CODE H2tg PLUGIN_MANUFACTURER_CODE H2xx
        IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE COPY_PLUGIN_AFTER_BUILD FALSE)
    juce_generate_juce_header(H2TestGain)
    target_sources(H2TestGain PRIVATE tests/TestGainPlugin/Plugin.cpp)
    target_compile_definitions(H2TestGain PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(H2TestGain PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()

target_link_libraries(H2LiveStudio
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
