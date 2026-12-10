cmake_minimum_required(VERSION 3.22)
project(STEMPEL VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

if(MSVC)
    # static runtime: no Visual C++ redistributable needed on the user's machine
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # the sources are UTF-8 (umlauts in labels)
    add_compile_options(/utf-8)
endif()

option(STEMPEL_BUILD_TESTS "Build the offline test tools" OFF)
set(STEMPEL_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (otherwise JUCE 8.0.15 is fetched)")

if(STEMPEL_JUCE_PATH)
    add_subdirectory(${STEMPEL_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Stempel
    COMPANY_NAME "trockenmoos"
    COMPANY_WEBSITE "https://www.trockenmoos.com"
    BUNDLE_ID "com.trockenmoos.stempel"
    PLUGIN_MANUFACTURER_CODE Trkm
    PLUGIN_CODE Stmp
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "STEMPEL"
    DESCRIPTION "Drum machine - fading seal impressions"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Scans of Christoph's ink drawings (assets/drawings/*.jpg|png): background and frame of the interface
file(GLOB STEMPEL_DRAWINGS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/drawings/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/drawings/*.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/drawings/*.jpeg")
juce_add_binary_data(StempelAssets
    NAMESPACE StempelAssets
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/assets/README.md" ${STEMPEL_DRAWINGS})

target_sources(Stempel PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Params.cpp
    Source/Voice.cpp
    Source/Presets.cpp)

target_include_directories(Stempel PRIVATE Source)

target_compile_definitions(Stempel PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Stempel
    PRIVATE
        StempelAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(STEMPEL_BUILD_TESTS)
    # links the plug-in code directly: sequencer and fading tests, WAV renders, GUI snapshots
    juce_add_console_app(StempelTests PRODUCT_NAME "StempelTests")
    target_sources(StempelTests PRIVATE tests/Tests.cpp)
    target_include_directories(StempelTests PRIVATE $<TARGET_PROPERTY:Stempel,INCLUDE_DIRECTORIES>)
    target_compile_definitions(StempelTests PRIVATE $<TARGET_PROPERTY:Stempel,COMPILE_DEFINITIONS>)
    target_link_libraries(StempelTests PRIVATE Stempel)

    # loads the built VST3 like a DAW would
    juce_add_console_app(StempelHostCheck PRODUCT_NAME "StempelHostCheck")
    target_sources(StempelHostCheck PRIVATE tests/HostCheck.cpp)
    target_compile_definitions(StempelHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(StempelHostCheck PRIVATE
        juce::juce_audio_processors juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
