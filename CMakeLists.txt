cmake_minimum_required(VERSION 3.22)
project(GlizzarineTransmitter VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

option(GZT_TESTS "Build the test tool in dev-tests" OFF)

# Audio effect that also takes MIDI: the voice comes in as audio, the KeyLab as MIDI.
juce_add_plugin(GlizzarineTransmitter
    COMPANY_NAME                "NebulaAudio"
    PLUGIN_MANUFACTURER_CODE    Nbla
    PLUGIN_CODE                 Gztx
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Glizzarine Transmitter"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    VST3_CATEGORIES             Fx)

target_sources(GlizzarineTransmitter PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp)

target_compile_definitions(GlizzarineTransmitter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(GlizzarineTransmitter
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test tool (-DGZT_TESTS=ON): renders every preset and checks clicks, peaks, loudness and many keys.
# The test source may sit in dev-tests/ or directly next to this file (flat upload to GitHub works too).
if(GZT_TESTS)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/dev-tests/qa.cpp)
        set(GZT_TESTDIR ${CMAKE_CURRENT_SOURCE_DIR}/dev-tests)
    else()
        set(GZT_TESTDIR ${CMAKE_CURRENT_SOURCE_DIR})
    endif()

    add_library(gzt_testlib STATIC PluginProcessor.cpp PluginEditor.cpp)
    target_include_directories(gzt_testlib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(gzt_testlib PUBLIC
        JUCE_STANDALONE_APPLICATION=1
        JUCE_USE_CURL=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Glizzarine Transmitter"
        JucePlugin_Build_VST3=0
        JucePlugin_Build_Standalone=0)
    target_link_libraries(gzt_testlib PUBLIC juce::juce_audio_utils juce::juce_recommended_config_flags)

    add_executable(qa ${GZT_TESTDIR}/qa.cpp)
    target_link_libraries(qa PRIVATE gzt_testlib)
    set_target_properties(qa PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/dev-tests)
endif()
