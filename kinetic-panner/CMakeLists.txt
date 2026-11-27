cmake_minimum_required(VERSION 3.22)
project(KineticPanner VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

option(KP_BUILD_PLUGIN "Build the JUCE plugin" ON)
option(KP_BUILD_TESTS  "Build the headless DSP tests" ON)

if(KP_BUILD_TESTS)
    enable_testing()
    add_executable(kp_tests Tests/EngineTests.cpp)
    target_include_directories(kp_tests PRIVATE Source)
    add_test(NAME engine COMMAND kp_tests)
endif()

if(NOT KP_BUILD_PLUGIN)
    return()
endif()

# Use a local JUCE checkout with -DJUCE_DIR=/path/to/JUCE, otherwise download it.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(KP_FORMATS VST3 Standalone)
set(KP_COPY_AFTER_BUILD FALSE)
if(APPLE)
    list(APPEND KP_FORMATS AU)
    # On macOS, install into ~/Library/Audio/Plug-Ins/{Components,VST3} after building,
    # which is where Logic looks for Audio Units.
    set(KP_COPY_AFTER_BUILD TRUE)
endif()

juce_add_plugin(KineticPanner
    COMPANY_NAME "Audio Tools"
    BUNDLE_ID "com.audiotools.kineticpanner"
    PLUGIN_MANUFACTURER_CODE Audt
    PLUGIN_CODE Kpan
    PRODUCT_NAME "Kinetic Panner"
    FORMATS ${KP_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${KP_COPY_AFTER_BUILD}
    AU_SANDBOX_SAFE TRUE
    DESCRIPTION "Energy-driven auto-panner"
    VST3_CATEGORIES Fx Spatial
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(KineticPanner PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(KineticPanner PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(KineticPanner
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
