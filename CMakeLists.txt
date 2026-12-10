cmake_minimum_required(VERSION 3.22)

# Windows: link the C++ runtime into the plugin, so it loads in FL Studio on any PC
# without the Visual C++ Redistributable being installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# macOS: one plugin for Apple Silicon and Intel Macs, macOS 10.13 and newer.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

# The plugin is called "#07654 v2" inside FL Studio. A "#" in a file or folder name breaks paths,
# links and shell commands, so everything on disk (the .vst3 bundle, the zips) uses "07654 v2" / "07654-v2".
# v2 is a separate plugin from the first #07654 (its own name, file and plugin code), so both can be
# installed side by side: projects made with the first one keep opening with it.
project(Synth07654 VERSION 2.0.0)

# Copies the finished plugin to the system VST3 folder after each build
# (C:\Program Files\Common Files\VST3 on Windows, needs administrator rights).
# Turn it off with -DPLUGIN_COPY_AFTER_BUILD=OFF and copy "07654 v2.vst3" yourself.
option(PLUGIN_COPY_AFTER_BUILD "Copy the VST3 to the system plugin folder after building" ON)
# Builds the test program in tests/ as well (it shares this JUCE download and the same compiler settings).
option(PLUGIN_BUILD_TESTS "Build the test program too" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Synth07654
    COMPANY_NAME "V/O/I/D"
    BUNDLE_ID com.void.synth07654v2
    PLUGIN_MANUFACTURER_CODE Void
    PLUGIN_CODE N76B
    FORMATS VST3
    PRODUCT_NAME "07654 v2"
    PLUGIN_NAME "#07654 v2"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${PLUGIN_COPY_AFTER_BUILD}
    VST3_CATEGORIES Instrument Synth)

# Makefile builds drop a "#" from compiler definitions without a word, which leaves the plugin with no
# name at all. So there the name goes to the compiler as "\04307654 v2": in C++, \043 is the code of "#".
# Xcode passes "#" through fine but drops the backslash (it would make the name "04307654 v2"), so it keeps
# the plain name. (juce_add_plugin above has already written "#07654 v2" into the bundle's info files.)
# The GitHub build checks the name that comes out on Windows and Mac.
if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
    set_target_properties(Synth07654 PROPERTIES JUCE_PLUGIN_NAME "\\04307654 v2")
endif()

# The source files; tests/CMakeLists.txt compiles the same list into the test program.
set(PLUGIN_SOURCES
    Source/Equalizer.h
    Source/Sampler.h
    Source/SynthVoice.h
    Source/Distortion.h
    Source/Reynolds.h
    Source/Fourier.h
    Source/Lorentz.h
    Source/GodFrequency.h
    Source/StringTheory.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/Presets.h
    Source/PresetSystem.h
    Source/LookAndFeel.h
    Source/EqGraph.h
    Source/Logo.h
    Source/PluginEditor.h
    Source/PluginEditor.cpp)
set(PLUGIN_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# Images built into the plugin: the emblem (assets/logo.png, made by tools/logo.py from docs/logo_drawing.jpg)
juce_add_binary_data(Synth07654Assets SOURCES assets/logo.png assets/logo_small.png)
set_target_properties(Synth07654Assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(Synth07654 PRIVATE ${PLUGIN_SOURCES})
target_compile_definitions(Synth07654 PUBLIC ${PLUGIN_DEFINITIONS})
target_link_libraries(Synth07654
    PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    Synth07654Assets
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(PLUGIN_BUILD_TESTS)
    add_subdirectory(tests)
endif()
