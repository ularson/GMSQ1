cmake_minimum_required(VERSION 3.22)

project(GMSQ1 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    # link the C++ runtime statically, so users don't need the Visual C++ redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# JUCE lives in ./JUCE (next to this file) and is downloaded there the first
# time. It is NOT inside the build folder, so deleting build/ doesn't trigger a
# new download. To use a JUCE checkout you already have, pass
#   -DJUCE_DIR=/path/to/JUCE
# ---------------------------------------------------------------------------
set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "JUCE checkout (downloaded here if missing)")

if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    find_package(Git REQUIRED)
    message(STATUS "Downloading JUCE 8.0.4 into ${JUCE_DIR} ...")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" clone --depth 1 --branch 8.0.4
                https://github.com/juce-framework/JUCE.git "${JUCE_DIR}"
        RESULT_VARIABLE JUCE_CLONE_RESULT)
    if(NOT JUCE_CLONE_RESULT EQUAL 0)
        message(FATAL_ERROR "Could not download JUCE. Check your internet connection, or clone JUCE yourself and pass -DJUCE_DIR=<path>.")
    endif()
endif()

add_subdirectory("${JUCE_DIR}" JUCE)

if(APPLE)
    set(GMSQ1_FORMATS Standalone VST3 AU)
else()
    set(GMSQ1_FORMATS Standalone VST3)
endif()

juce_add_plugin(GMSQ1
    COMPANY_NAME                "GreyMatters"
    BUNDLE_ID                   com.greymatters.gmsq1
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Grmt
    PLUGIN_CODE                 Gsq1
    FORMATS                     ${GMSQ1_FORMATS}
    PRODUCT_NAME                "GMSQ1")

target_sources(GMSQ1 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SynthVoice.cpp)

target_compile_definitions(GMSQ1 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(GMSQ1
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
