cmake_minimum_required(VERSION 3.22)
project(CoroaAmp VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE 8.0.6 (versao fixa, a que este codigo espera).
# Se voce ja tiver o JUCE clonado, aponte com -DJUCE_DIR=~/JUCE;
# senao ele e baixado automaticamente na primeira compilacao.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(COROA_FORMATS AU VST3 Standalone)
else()
    set(COROA_FORMATS VST3 Standalone)
endif()

juce_add_plugin(CoroaAmp
    COMPANY_NAME "Kralinfo"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O Coroa Amp precisa da entrada de audio para processar o som da sua guitarra."
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Kral
    PLUGIN_CODE CoAm
    FORMATS ${COROA_FORMATS}
    PRODUCT_NAME "Coroa Amp")

target_sources(CoroaAmp PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(CoroaAmp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(CoroaAmp PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
