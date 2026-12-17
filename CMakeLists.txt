cmake_minimum_required(VERSION 3.22)

project(VRIJEME VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")   # Universal (Apple Silicon + Intel)
endif()
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------------------------
# JUCE: koristi lokalni folder ako postoji (-DJUCE_DIR=...), inace ga preuzmi
# ---------------------------------------------------------------------------
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Vrijeme
    PRODUCT_NAME              "VRIJEME"
    COMPANY_NAME              "fiftyONE3"
    BUNDLE_ID                 "com.fiftyone3.vrijeme"
    PLUGIN_MANUFACTURER_CODE  Fyo3
    PLUGIN_CODE               Vrjm
    FORMATS                   VST3 AU Standalone
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         TRUE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           Fx Delay Pitch Shift
    AU_MAIN_TYPE              kAudioUnitType_MusicEffect
    DESCRIPTION               "Time-warp pedal: tape speed, reverse, pitch, stretch, hold, random")

target_sources(Vrijeme PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp)

target_include_directories(Vrijeme PRIVATE Source)

# ---------------------------------------------------------------------------
# Resursi: Montserrat font (uvijek) + logo (Resources/logo.png / .svg / .jpg)
# ---------------------------------------------------------------------------
set(VRIJEME_RESOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-Regular.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-SemiBold.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-ExtraBold.ttf")

set(VRIJEME_LOGO "")
foreach(ext png svg jpg jpeg)
    if(NOT VRIJEME_LOGO AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/logo.${ext}")
        set(VRIJEME_LOGO "${CMAKE_CURRENT_SOURCE_DIR}/Resources/logo.${ext}")
    endif()
endforeach()

if(VRIJEME_LOGO)
    message(STATUS "VRIJEME: koristim logo ${VRIJEME_LOGO}")
    list(APPEND VRIJEME_RESOURCES "${VRIJEME_LOGO}")
    target_compile_definitions(Vrijeme PRIVATE VRIJEME_HAS_LOGO=1)
else()
    message(STATUS "VRIJEME: logo nije pronadjen u Resources/ -> crta se privremena kocka")
    target_compile_definitions(Vrijeme PRIVATE VRIJEME_HAS_LOGO=0)
endif()

juce_add_binary_data(VrijemeAssets SOURCES ${VRIJEME_RESOURCES})
target_link_libraries(Vrijeme PRIVATE VrijemeAssets)

target_compile_definitions(Vrijeme PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    target_compile_options(Vrijeme PRIVATE /utf-8)
endif()

target_link_libraries(Vrijeme
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Automatski testovi (cmake -DVRIJEME_BUILD_TESTS=ON), pokrecu se i u CI-ju
# ---------------------------------------------------------------------------
option(VRIJEME_BUILD_TESTS "Build VrijemeTests verification app" OFF)
if(VRIJEME_BUILD_TESTS)
    juce_add_console_app(VrijemeTests PRODUCT_NAME "VrijemeTests")
    target_sources(VrijemeTests PRIVATE
        tests/PluginTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PresetManager.cpp)
    target_include_directories(VrijemeTests PRIVATE Source)
    target_compile_definitions(VrijemeTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 VRIJEME_HAS_LOGO=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    if(MSVC)
        target_compile_options(VrijemeTests PRIVATE /utf-8)
    endif()
    target_link_libraries(VrijemeTests PRIVATE
        VrijemeAssets
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
