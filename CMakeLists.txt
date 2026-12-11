cmake_minimum_required(VERSION 3.22)

# Static MSVC runtime: the plugin needs no Visual C++ Redistributable on the target PC
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(MateoStudioChain VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MATEO_BUILD_TESTS "Build the offline test tool (Linux/CI only)" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(MateoStudioChainData
    HEADER_NAME MateoBinaryData.h
    NAMESPACE   MateoBinary
    SOURCES
        Resources/Inter-Medium.otf
        Resources/Inter-Bold.otf
        Resources/InterDisplay-Black.otf)

set(MATEO_SOURCES
    Source/Params.cpp
    Source/Presets.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/GUI/Theme.cpp
    Source/GUI/Widgets.cpp
    Source/GUI/Displays.cpp
    Source/GUI/ModulePanels.cpp
    Source/GUI/MeterColumn.cpp)

set(MATEO_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

juce_add_plugin(MateoStudioChain
    COMPANY_NAME             "Mateo"
    COMPANY_WEBSITE          ""
    PRODUCT_NAME             "Mateo Studio Chain"
    PLUGIN_MANUFACTURER_CODE Mteo
    PLUGIN_CODE              MtSc
    FORMATS                  VST3
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES          Fx Mastering
    COPY_PLUGIN_AFTER_BUILD  FALSE)

target_sources(MateoStudioChain PRIVATE ${MATEO_SOURCES})
target_compile_definitions(MateoStudioChain PUBLIC ${MATEO_DEFINITIONS})
target_include_directories(MateoStudioChain PRIVATE Source)

if (MSVC)
    target_compile_options(MateoStudioChain PRIVATE /utf-8 /MP)
endif()

target_link_libraries(MateoStudioChain
    PRIVATE
        MateoStudioChainData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Offline test tool: renders audio through the processor and screenshots the GUI
# ---------------------------------------------------------------------------
if (MATEO_BUILD_TESTS)
    juce_add_console_app(MateoTest PRODUCT_NAME "MateoTest")
    target_sources(MateoTest PRIVATE tools/MateoTest.cpp ${MATEO_SOURCES})
    target_include_directories(MateoTest PRIVATE Source)
    target_compile_definitions(MateoTest PRIVATE ${MATEO_DEFINITIONS} MATEO_TEST_BUILD=1)
    target_link_libraries(MateoTest
        PRIVATE
            MateoStudioChainData
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_recommended_config_flags)
endif()
