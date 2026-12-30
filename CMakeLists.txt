cmake_minimum_required(VERSION 3.22)

# MBStudio91 Giovane6 - polifonico analogico a sei voci, motore scritto da zero.
project(Giovane6 VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

include(FetchContent)
set(JUCE_DIR "" CACHE PATH "Percorso di una copia locale di JUCE")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Motore senza JUCE: serve anche allo strumento di prova
add_library(giovane6_engine STATIC Source/Synth.cpp)
target_include_directories(giovane6_engine PUBLIC Source)
target_compile_definitions(giovane6_engine PUBLIC _USE_MATH_DEFINES)

add_executable(giovane6_render tools/render.cpp)
target_link_libraries(giovane6_render PRIVATE giovane6_engine)

set(G6_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND G6_FORMATS AU)
endif()

juce_add_plugin(Giovane6
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.giovane6"
    PRODUCT_NAME "Giovane6"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mg6x
    FORMATS ${G6_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/giovane6_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(Giovane6)

set(G6_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(Giovane6 PRIVATE ${G6_SOURCES})

target_compile_definitions(Giovane6 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(Giovane6
    PRIVATE
        giovane6_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Prova del pannello senza DAW (solo per lo sviluppo)
option(G6_SNAPSHOT "Compila lo strumento di prova del pannello" OFF)
if(G6_SNAPSHOT)
    juce_add_gui_app(Giovane6Snapshot PRODUCT_NAME "Giovane6 Snapshot")
    mbstudio_ui_add(Giovane6Snapshot)
    target_sources(Giovane6Snapshot PRIVATE tools/snapshot.cpp ${G6_SOURCES})
    target_compile_definitions(Giovane6Snapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Giovane6" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(Giovane6Snapshot PRIVATE giovane6_engine juce::juce_audio_utils)
    juce_add_console_app(Giovane6Bank PRODUCT_NAME "Giovane6 Bank")
    mbstudio_ui_add(Giovane6Bank)
    target_sources(Giovane6Bank PRIVATE tools/bank.cpp ${G6_SOURCES})
    target_compile_definitions(Giovane6Bank PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Giovane6" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(Giovane6Bank PRIVATE giovane6_engine juce::juce_audio_utils)
endif()
