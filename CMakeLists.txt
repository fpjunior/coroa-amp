cmake_minimum_required(VERSION 3.24)
project(CoroaAmp VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "macOS minimo")

option(COROA_WITH_NAM "Suporte a capturas Neural Amp Modeler" ON)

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

if(WIN32)
    # o .exe nao depende do "Visual C++ Redistributable" instalado
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # copiar o VST3 para "Program Files" exige administrador e derruba o build
    set(COROA_COPY FALSE)
else()
    set(COROA_COPY TRUE)
endif()

juce_add_plugin(CoroaAmp
    COMPANY_NAME "Kralinfo"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O Coroa Amp precisa da entrada de audio para processar o som da sua guitarra."
    COPY_PLUGIN_AFTER_BUILD ${COROA_COPY}
    PLUGIN_MANUFACTURER_CODE Kral
    PLUGIN_CODE CoAm
    FORMATS ${COROA_FORMATS}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/img/icone.png" # icone do app
    PRODUCT_NAME "Coroa Amp")

target_sources(CoroaAmp PRIVATE
    Source/DelayPanel.cpp
    Source/LiveView.cpp
    Source/MidiMap.cpp
    Source/ModPanel.cpp
    Source/NamSlot.cpp
    Source/PedalPanel.cpp
    Source/ReverbPanel.cpp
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

# Windows: driver ASIO das interfaces de audio (Ampero, Focusrite etc.).
# Cabecalhos oficiais da Steinberg (licenca ASIO propria ou GPLv3).
if(WIN32)
    include(FetchContent)
    FetchContent_Declare(asio
        GIT_REPOSITORY https://github.com/audiosdk/asio.git
        GIT_TAG 496a0765b8bb9c26f764f22f9a9712a937177db2)
    FetchContent_MakeAvailable(asio)
    target_include_directories(CoroaAmp PRIVATE "${asio_SOURCE_DIR}/common")
    target_compile_definitions(CoroaAmp PUBLIC JUCE_ASIO=1)
endif()

# Imagens da interface
juce_add_binary_data(CoroaArt NAMESPACE ArtData HEADER_NAME ArtData.h SOURCES
    assets/img/amp.png
    assets/img/cab.png
    assets/img/knob.png
    assets/img/chave.png
    assets/img/knob_pedal.png
    assets/img/pedal_delay.png
    assets/img/logo.png
    assets/img/pedal_comp.png
    assets/img/pedal_drive.png
    assets/img/pedal_mod.png
    assets/img/pedal_reverb.png
    assets/img/fundo.jpg
    assets/img/live/live_board.png
    assets/img/live/live_comp.png
    assets/img/live/live_drive.png
    assets/img/live/live_mod.png
    assets/img/live/live_delay.png
    assets/img/live/live_reverb.png
    assets/img/live/live_foot.png
    assets/img/live/live_knob_black.png
    assets/img/live/live_knob_gold.png
    assets/img/live/live_knob_silver.png
    assets/img/live/live_plug_side.png
    assets/img/live/live_plug_top.png
    assets/img/live/live_plug_dc.png)
set_target_properties(CoroaArt PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(CoroaAmp PRIVATE CoroaArt)

# A caixa tambem le os IRs desta pasta direto, sem precisar recompilar.
target_compile_definitions(CoroaAmp PRIVATE
    COROA_LOCAL_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/local")

# Capturas (.nam) e IRs (.wav) em assets/local sao embutidos no plugin.
# A pasta esta no .gitignore: arquivos de terceiros nao vao para o repositorio.
file(GLOB COROA_LOCAL_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/local/*.nam"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/local/*.wav")
if(COROA_LOCAL_FILES)
    juce_add_binary_data(CoroaLocal NAMESPACE LocalData HEADER_NAME LocalData.h
        SOURCES ${COROA_LOCAL_FILES})
    set_target_properties(CoroaLocal PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(CoroaAmp PRIVATE CoroaLocal)
    target_compile_definitions(CoroaAmp PUBLIC COROA_HAS_LOCAL=1)
endif()

target_compile_definitions(CoroaAmp PUBLIC COROA_WITH_NAM=$<BOOL:${COROA_WITH_NAM}>)

# NeuralAmpModelerCore (MIT) + Eigen. Commit fixo, baixado na primeira compilacao.
if(COROA_WITH_NAM)
    include(FetchContent)
    FetchContent_Declare(nam
        GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
        GIT_TAG 98e6836298529c130241c3a54fc990a2c841f3ec
        GIT_SUBMODULES Dependencies/eigen
        SOURCE_SUBDIR nao_usar_cmake_do_nam) # so queremos os fontes
    FetchContent_MakeAvailable(nam)

    file(GLOB_RECURSE NAM_SOURCES "${nam_SOURCE_DIR}/NAM/*.cpp")
    add_library(nam_core STATIC ${NAM_SOURCES})
    target_include_directories(nam_core SYSTEM PUBLIC
        "${nam_SOURCE_DIR}"
        "${nam_SOURCE_DIR}/Dependencies/eigen"
        "${nam_SOURCE_DIR}/Dependencies/nlohmann")
    target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
    set_target_properties(nam_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # WHOLE_ARCHIVE: as arquiteturas do NAM se registram sozinhas e o linker
    # descartaria esses registros sem isso.
    target_link_libraries(CoroaAmp PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>")
endif()

# Teste rapido: abre uma captura (.nam) e processa audio.
if(COROA_WITH_NAM)
    juce_add_console_app(CoroaNamTest)
    target_sources(CoroaNamTest PRIVATE tests/NamTest.cpp Source/NamSlot.cpp)
    target_compile_definitions(CoroaNamTest PRIVATE COROA_WITH_NAM=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(CoroaNamTest PRIVATE juce::juce_audio_processors
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>")
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/nam_dir.txt" CONTENT "${nam_SOURCE_DIR}")
endif()
