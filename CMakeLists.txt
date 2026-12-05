cmake_minimum_required(VERSION 3.24)

# macOS Universal Binary (Apple Silicon arm64 + Intel x86_64) must be configured before project()
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Target macOS architectures" FORCE)
    endif()
endif()

project(ForestGreenCompressor VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Fetch JUCE 8 automatically for zero-configuration cloud/local builds
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ForestGreenCompressor
    COMPANY_NAME                "Gemini Audio"
    COMPANY_COPYRIGHT           "Copyright (c) 2026 Gemini Audio"
    BUNDLE_ID                   "com.geminiaudio.forestgreencompressor"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    GmAu
    PLUGIN_CODE                 FgCp
    FORMATS                     AU VST3
    AU_MAIN_TYPE                kAudioUnitType_Effect
    PRODUCT_NAME                "Forest Green Compressor"
)

target_sources(ForestGreenCompressor
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/CircuitConstants.h
        Source/DSP/OpticalSidechain.h
        Source/DSP/AnalogColoration.h
        Source/DSP/ToneNetwork.h
        Source/DSP/ForestGreenDSP.h
        Source/GUI/PedalLookAndFeel.cpp
        Source/GUI/PedalLookAndFeel.h
)

target_include_directories(ForestGreenCompressor
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_definitions(ForestGreenCompressor
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(ForestGreenCompressor
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
