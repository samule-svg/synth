# #07654 tests (optional; not needed to build or use the plugin).
# Built from the main CMakeLists.txt when PLUGIN_BUILD_TESTS is ON, so it shares the JUCE download,
# the source list and the compiler settings with the plugin:
#
#   cmake -B build -DPLUGIN_BUILD_TESTS=ON -DPLUGIN_COPY_AFTER_BUILD=OFF
#   cmake --build build --config Release
#   build/tests/Synth07654Tests_artefacts/Release/Synth07654Tests  "build/Synth07654_artefacts/Release/VST3/07654 v2.vst3"
#
# The program
#   1. plays the synth directly through a series of stress tests, and
#   2. loads the built "07654 v2.vst3" like a host (FL Studio) would and checks it.

juce_add_console_app(Synth07654Tests PRODUCT_NAME "Synth07654Tests")

set(TEST_PLUGIN_SOURCES ${PLUGIN_SOURCES})
list(TRANSFORM TEST_PLUGIN_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")

target_sources(Synth07654Tests PRIVATE
    Synth07654Tests.cpp
    ${TEST_PLUGIN_SOURCES})

target_include_directories(Synth07654Tests PRIVATE "${PROJECT_SOURCE_DIR}/Source")

target_compile_definitions(Synth07654Tests PRIVATE
    ${PLUGIN_DEFINITIONS}
    JUCE_PLUGINHOST_VST3=1
    JUCE_STANDALONE_APPLICATION=1
    JUCE_MODAL_LOOPS_PERMITTED=1)

target_link_libraries(Synth07654Tests PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    Synth07654Assets
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
