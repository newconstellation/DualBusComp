cmake_minimum_required(VERSION 3.22)

project(DualBus VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal build" FORCE)
endif()

# --- JUCE ---------------------------------------------------------------
# Use a local checkout with -DDBC_JUCE_PATH=/path/to/JUCE, otherwise fetch the pinned tag.
set(DBC_JUCE_PATH "" CACHE PATH "Optional local JUCE checkout")
if(DBC_JUCE_PATH)
    add_subdirectory(${DBC_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

option(DBC_BUILD_TESTS "Build the offline DSP tests (null test etc.)" ON)

set(DBC_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DBC_FORMATS AU)
endif()

juce_add_plugin(DualBus
    COMPANY_NAME "New Constellation"
    BUNDLE_ID "com.newconstellation.dualbus"
    PLUGIN_MANUFACTURER_CODE Ncst
    PLUGIN_CODE Dbus
    FORMATS ${DBC_FORMATS}
    PRODUCT_NAME "Dual Bus"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect)

juce_add_binary_data(DualBusFonts
    HEADER_NAME DualBusFonts.h
    NAMESPACE DualBusFonts
    SOURCES
        Resources/fonts/Barlow-Medium.ttf
        Resources/fonts/Barlow-SemiBold.ttf
        Resources/fonts/Barlow-Bold.ttf
        Resources/fonts/Michroma-Regular.ttf
        Resources/fonts/EBGaramond.ttf)

set(DBC_DSP_SOURCES
    Source/dsp/Engine.cpp
    Source/dsp/Compressors.cpp
    Source/dsp/Loudness.cpp)

target_sources(DualBus PRIVATE
    ${DBC_DSP_SOURCES}
    Source/Params.cpp
    Source/Presets.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/GraphiteLookAndFeel.cpp
    Source/ui/Widgets.cpp
    Source/ui/MainPanel.cpp
    Source/ui/AdvancedDrawer.cpp
    Source/ui/Hardware.cpp)

target_include_directories(DualBus PRIVATE Source)

target_compile_definitions(DualBus PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DualBus
    PRIVATE
        DualBusFonts
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Offline tests -------------------------------------------------------
if(DBC_BUILD_TESTS)
    juce_add_console_app(DualBusTests PRODUCT_NAME "DualBusTests")
    target_sources(DualBusTests PRIVATE tests/DspTests.cpp ${DBC_DSP_SOURCES})
    target_include_directories(DualBusTests PRIVATE Source)
    target_compile_definitions(DualBusTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(DualBusTests
        PRIVATE juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    enable_testing()
    add_test(NAME DualBusTests COMMAND DualBusTests)
endif()

# --- Editor snapshot tool (design review, CI screenshots) ---------------------
option(DBC_BUILD_SNAPSHOT "Build the editor snapshot tool" OFF)
if(DBC_BUILD_SNAPSHOT)
    juce_add_console_app(DualBusSnapshot PRODUCT_NAME "DualBusSnapshot")
    target_sources(DualBusSnapshot PRIVATE tests/Snapshot.cpp)
    target_include_directories(DualBusSnapshot PRIVATE Source)
    target_compile_definitions(DualBusSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(DualBusSnapshot PRIVATE DualBus juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
