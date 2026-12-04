cmake_minimum_required(VERSION 3.22)

# Mindest-macOS 11.0 – muss VOR project() stehen, sonst gilt der Wert nicht für alle Ziele
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Mindest-macOS")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal Binary")
endif()

project(KaskadeP8 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokaler Pfad (-DKASKADE_JUCE_PATH=...) oder automatischer Download
set(KASKADE_JUCE_PATH "" CACHE PATH "Pfad zu einem JUCE-Checkout (leer = herunterladen)")
if(KASKADE_JUCE_PATH)
    add_subdirectory(${KASKADE_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(KASKADE_FORMATS VST3)
option(KASKADE_STANDALONE "Standalone-App mitbauen" ON)
if(KASKADE_STANDALONE)
    list(APPEND KASKADE_FORMATS Standalone)
endif()

juce_add_plugin(KaskadeP8
    COMPANY_NAME "Kontakte"
    COMPANY_WEBSITE ""
    BUNDLE_ID "de.kontakte.kaskadep8"
    PLUGIN_MANUFACTURER_CODE Ktk7
    PLUGIN_CODE Kp8s
    PRODUCT_NAME "Kaskade P8"
    DESCRIPTION "Polyphonic ladder synthesizer"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    FORMATS ${KASKADE_FORMATS})

file(GLOB KASKADE_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Resources/*.png
                            ${CMAKE_CURRENT_SOURCE_DIR}/Resources/*.jpg
                            ${CMAKE_CURRENT_SOURCE_DIR}/Resources/*.ttf)
juce_add_binary_data(KaskadeAssets SOURCES ${KASKADE_RESOURCES})

target_sources(KaskadeP8 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(KaskadeP8 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(KaskadeP8
    PRIVATE KaskadeAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Offline-Test: lädt den Prozessor ohne Host, spielt Noten, rendert die Oberfläche als PNG
option(KASKADE_TESTS "Testprogramm bauen" OFF)
if(KASKADE_TESTS)
    juce_add_console_app(KaskadeTest PRODUCT_NAME "KaskadeTest")
    target_sources(KaskadeTest PRIVATE tests/plugin_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(KaskadeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 KASKADE_TEST=1 JucePlugin_Name="Kaskade P8" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(KaskadeTest PRIVATE KaskadeAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(KaskadeHostTest PRODUCT_NAME "KaskadeHostTest")
    target_sources(KaskadeHostTest PRIVATE tests/host_test.cpp)
    target_compile_definitions(KaskadeHostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(KaskadeHostTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
