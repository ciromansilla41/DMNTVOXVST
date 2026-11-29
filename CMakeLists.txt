cmake_minimum_required(VERSION 3.22)

# Runtime estatico: el plugin no necesita instalar Visual C++ Redistributable en tu PC.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(VOX_DMNT VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 7.0.12
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VoxDmnt
    COMPANY_NAME "VOX"
    PLUGIN_MANUFACTURER_CODE Vxdm
    PLUGIN_CODE Vxd1
    FORMATS VST3
    PRODUCT_NAME "VOX DMNT"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx)

juce_add_binary_data(VoxAssets SOURCES
    assets/logo_big.jpg
    assets/logo_small.jpg)

target_sources(VoxDmnt PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Params.h
    Source/Dsp.h
    Source/DspFx.h)

target_compile_definitions(VoxDmnt PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VoxDmnt
    PRIVATE
        VoxAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
