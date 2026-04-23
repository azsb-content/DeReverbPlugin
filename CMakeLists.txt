cmake_minimum_required(VERSION 3.22)
project(DeReverb VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# --------------------------------------------------------------------
# Locate JUCE.
#
# Local development:
#   - Uses the JUCE checkout already at ~/Documents/JUCE if present.
# CI / fresh machines:
#   - Falls back to FetchContent, which downloads JUCE automatically.
# --------------------------------------------------------------------
if(EXISTS "$ENV{HOME}/Documents/JUCE/CMakeLists.txt")
    message(STATUS "Using local JUCE at $ENV{HOME}/Documents/JUCE")
    add_subdirectory("$ENV{HOME}/Documents/JUCE" "${CMAKE_BINARY_DIR}/JUCE")
else()
    message(STATUS "Local JUCE not found - downloading via FetchContent")
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(DeReverb
    COMPANY_NAME            "DylanHeckert"
    BUNDLE_ID               com.dylanheckert.dereverb
    PLUGIN_MANUFACTURER_CODE Dylh
    PLUGIN_CODE             Drvb
    FORMATS                 AU VST3 Standalone
    PRODUCT_NAME            "DeReverb"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(DeReverb PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(DeReverb PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(DeReverb PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
