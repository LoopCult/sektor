cmake_minimum_required(VERSION 3.22)

# These must be set before project(): macOS 11 and newer, Apple Silicon + Intel in one binary.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version" FORCE)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures" FORCE)

project(Sektor VERSION 1.0.2)

set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(SektorAssets SOURCES
    Resources/logo.png
    Resources/Fonts/InstrumentSans-Regular.ttf
    Resources/Fonts/InstrumentSans-Bold.ttf)

set(SEKTOR_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

juce_add_plugin(Sektor
    COMPANY_NAME "Loop Cult"
    PLUGIN_MANUFACTURER_CODE LpCt
    PLUGIN_CODE Sktr
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Sektor"
    BUNDLE_ID com.loopcult.sektor
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Sektor PRIVATE ${SEKTOR_SOURCES})

target_compile_definitions(Sektor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Sektor PRIVATE
    SektorAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# Offline test: cmake --build build --target SektorTest
juce_add_console_app(SektorTest PRODUCT_NAME "SektorTest")
set_target_properties(SektorTest PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(SektorTest PRIVATE Test/SektorTest.cpp ${SEKTOR_SOURCES})
target_compile_definitions(SektorTest PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1
    JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(SektorTest PRIVATE
    SektorAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags)
