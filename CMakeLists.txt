cmake_minimum_required(VERSION 3.22)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)
project(CrayVocalRider VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(RIDER_SOURCES
    Source/DSP/SpectralAnalyzer.cpp
    Source/DSP/PerceptualAnalyzer.cpp
    Source/DSP/VocalActivityDetector.cpp
    Source/DSP/GainDecisionEngine.cpp
    Source/DSP/TakeAnalysis.cpp
    Source/DSP/RiderEngine.cpp
    Source/Plugin/Parameters.cpp
    Source/Plugin/AutomationManager.cpp
    Source/Plugin/PresetManager.cpp
    Source/Plugin/PluginProcessor.cpp
    Source/GUI/Theme.cpp
    Source/GUI/Controls.cpp
    Source/GUI/Meters.cpp
    Source/GUI/GainGraph.cpp
    Source/GUI/PluginEditor.cpp)

set(RIDER_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

set(RIDER_MODULES
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics)

set(RIDER_FLAGS
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- the plug-in
juce_add_plugin(CrayVocalRider
    COMPANY_NAME "CRAY LDR"
    BUNDLE_ID "com.crayldr.vocalrider"
    PLUGIN_MANUFACTURER_CODE Cray
    PLUGIN_CODE CrVr
    FORMATS VST3
    PRODUCT_NAME "CRAY LDR Vocal Rider"
    DESCRIPTION "Perceptual vocal rider with host automation"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics)

target_sources(CrayVocalRider PRIVATE ${RIDER_SOURCES} Source/Plugin/PluginEntry.cpp)
target_compile_definitions(CrayVocalRider PUBLIC ${RIDER_DEFINITIONS})
target_link_libraries(CrayVocalRider PRIVATE ${RIDER_MODULES} PUBLIC ${RIDER_FLAGS})

# ---------------------------------------------------------------- tests, offline renderer and screenshots
option(RIDER_BUILD_LAB "Build the test and measurement tool" ON)
if(RIDER_BUILD_LAB)
    juce_add_console_app(CrayRiderLab PRODUCT_NAME "CrayRiderLab")
    target_sources(CrayRiderLab PRIVATE ${RIDER_SOURCES} Tests/Lab.cpp Tests/SyntheticVoice.cpp Tests/EngineTests.cpp Tests/PluginTests.cpp Tests/HostBench.cpp)
    target_compile_definitions(CrayRiderLab PRIVATE ${RIDER_DEFINITIONS} JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_STANDALONE_APPLICATION=1 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(CrayRiderLab PRIVATE ${RIDER_MODULES} juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
