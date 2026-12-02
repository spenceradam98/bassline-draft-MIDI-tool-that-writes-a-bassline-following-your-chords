cmake_minimum_required(VERSION 3.22)

# macOS 11 (Big Sur) on Intel is the minimum; build universal (x86_64 + arm64).
# No -march flags anywhere: everything is scalar C++ and runs on any x86-64 (no AVX2 needed).
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # static CRT: no VC++ redist needed
endif()
project(BasslineDraft VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Core engine (no JUCE dependency, unit-testable) ----
add_library(bassline_engine STATIC
    Source/engine/Theory.cpp
    Source/engine/Styles.cpp
    Source/engine/BassEngine.cpp
    Source/engine/Presets.cpp)
target_include_directories(bassline_engine PUBLIC Source/engine)
set_target_properties(bassline_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(BASSLINE_BUILD_TESTS "Build engine tests" ON)
if(BASSLINE_BUILD_TESTS)
    add_executable(bassline_tests tests/EngineTests.cpp)
    target_link_libraries(bassline_tests PRIVATE bassline_engine)
    enable_testing()
    add_test(NAME engine COMMAND bassline_tests)
endif()

option(BASSLINE_BUILD_PLUGIN "Build the JUCE plugin" ON)
if(NOT BASSLINE_BUILD_PLUGIN)
    return()
endif()

# ---- JUCE ----
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(BASSLINE_PLUGIN_SOURCES
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/EditorWindow.cpp
    Source/plugin/EditorLayout.cpp
    Source/plugin/Themes.cpp)

function(bassline_configure target)
    target_sources(${target} PRIVATE ${BASSLINE_PLUGIN_SOURCES})
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(${target}
        PRIVATE
            bassline_engine
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

set(BASSLINE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BASSLINE_FORMATS AU)
endif()

# Main build: loads as an instrument with MIDI out in every VST3 host (route its MIDI to the
# bass synth's track), plus AU on macOS and a standalone app with MIDI in/out device selection.
juce_add_plugin(BasslineDraft
    COMPANY_NAME "Bassline Draft"
    PLUGIN_MANUFACTURER_CODE Bsld
    PLUGIN_CODE Bld1
    FORMATS ${BASSLINE_FORMATS}
    PRODUCT_NAME "Bassline Draft"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator)
bassline_configure(BasslineDraft)

# Logic Pro's MIDI FX slot needs a dedicated AU MIDI-effect ("aumi") build.
if(APPLE)
    juce_add_plugin(BasslineDraftMidiFX
        COMPANY_NAME "Bassline Draft"
        PLUGIN_MANUFACTURER_CODE Bsld
        PLUGIN_CODE Bldm
        FORMATS AU
        PRODUCT_NAME "Bassline Draft MIDI FX"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        AU_MAIN_TYPE kAudioUnitType_MIDIProcessor)
    bassline_configure(BasslineDraftMidiFX)
endif()

# ---- UI snapshot + plugin smoke test (renders the editor to PNG for docs; not shipped) ----
option(BASSLINE_BUILD_SNAPSHOT "Build the UI snapshot / smoke-test tool" OFF)
if(BASSLINE_BUILD_SNAPSHOT)
    juce_add_console_app(BasslineSnapshot PRODUCT_NAME "BasslineSnapshot")
    target_sources(BasslineSnapshot PRIVATE tools/Snapshot.cpp ${BASSLINE_PLUGIN_SOURCES})
    target_compile_definitions(BasslineSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Bassline Draft" JucePlugin_IsMidiEffect=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(BasslineSnapshot PRIVATE bassline_engine juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
