cmake_minimum_required(VERSION 3.22)

project(PPMVUMeter VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(PPMVUMeter
    COMPANY_NAME "dartarthur"
    PLUGIN_MANUFACTURER_CODE Dart
    PLUGIN_CODE Ppmv
    FORMATS VST3
    PRODUCT_NAME "PPM VU Meter"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Analyzer
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(PpmFonts
    HEADER_NAME FontData.h
    NAMESPACE FontData
    SOURCES
        Resources/BarlowCondensed-Medium.ttf
        Resources/BarlowCondensed-SemiBold.ttf)

target_sources(PPMVUMeter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

if(MSVC)
    target_compile_options(PPMVUMeter PRIVATE /utf-8)
endif()

target_compile_definitions(PPMVUMeter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PPMVUMeter
    PRIVATE
        PpmFonts
        juce::juce_audio_utils
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
