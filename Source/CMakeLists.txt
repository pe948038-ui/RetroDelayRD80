cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no VC++ redistributable needed
project(RetroDelayRD80 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_PATH "" CACHE PATH "Optional local JUCE checkout")
option(RD80_COPY_AFTER_BUILD "Copy the VST3 to the per-user VST3 folder" ON)

if(JUCE_PATH)
    add_subdirectory("${JUCE_PATH}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                              GIT_TAG 9.0.6 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(RetroDelayRD80
    PRODUCT_NAME "RETRODELAY RD-80"
    COMPANY_NAME "PetizoOrejudo"
    PLUGIN_MANUFACTURER_CODE Ptzo
    PLUGIN_CODE Rd80
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Delay
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD ${RD80_COPY_AFTER_BUILD}
    VST3_COPY_DIR "$ENV{LOCALAPPDATA}/Programs/Common/VST3")

target_sources(RetroDelayRD80 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp)

target_compile_definitions(RetroDelayRD80 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(RetroDelayRD80
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(RetroDelayRD80 PUBLIC /utf-8)
endif()
