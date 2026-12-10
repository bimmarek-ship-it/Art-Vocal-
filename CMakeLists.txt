cmake_minimum_required(VERSION 3.22)

# Runtime do Visual C++ embutido no plugin: nao exige instalar o VC++ Redistributable no PC do usuario.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(ArtVocal VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# VST3 + Standalone (programa .exe para abrir o plugin sem DAW)
juce_add_plugin(ArtVocal
    COMPANY_NAME "ArtAudio"
    PRODUCT_NAME "Art Vocal"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE ArtA
    PLUGIN_CODE ArVo
    COPY_PLUGIN_AFTER_BUILD FALSE)

# ---------------------------------------------------------------------------------------------
# Suporte a ASIO (ASIO4ALL e placas com driver ASIO) no Standalone. OPCIONAL.
# O ASIO SDK da Steinberg tem licenca propria e NAO vem neste projeto: baixe em steinberg.net/asiosdk
# e aponte a pasta com -DARTVOCAL_ASIO_SDK_DIR="C:/caminho/asiosdk" (a que contem a pasta "common").
# Sem esta opcao o programa funciona normalmente com WASAPI/DirectSound.
# ---------------------------------------------------------------------------------------------
set(ARTVOCAL_ASIO_SDK_DIR "" CACHE PATH "Pasta do ASIO SDK da Steinberg (contem common/iasiodrv.h). Opcional.")
if(WIN32 AND ARTVOCAL_ASIO_SDK_DIR)
    if(EXISTS "${ARTVOCAL_ASIO_SDK_DIR}/common/iasiodrv.h")
        set(ARTVOCAL_ASIO_INCLUDES
            "${ARTVOCAL_ASIO_SDK_DIR}/common"
            "${ARTVOCAL_ASIO_SDK_DIR}/host"
            "${ARTVOCAL_ASIO_SDK_DIR}/host/pc")
    elseif(EXISTS "${ARTVOCAL_ASIO_SDK_DIR}/iasiodrv.h")
        set(ARTVOCAL_ASIO_INCLUDES "${ARTVOCAL_ASIO_SDK_DIR}")
    else()
        message(FATAL_ERROR "ARTVOCAL_ASIO_SDK_DIR nao contem iasiodrv.h: ${ARTVOCAL_ASIO_SDK_DIR}")
    endif()
    message(STATUS "ASIO habilitado (SDK em ${ARTVOCAL_ASIO_SDK_DIR})")
    target_include_directories(ArtVocal PRIVATE ${ARTVOCAL_ASIO_INCLUDES})
    target_compile_definitions(ArtVocal PUBLIC JUCE_ASIO=1)
else()
    message(STATUS "ASIO desabilitado (defina ARTVOCAL_ASIO_SDK_DIR para habilitar)")
endif()

target_sources(ArtVocal PRIVATE
    Source/ChoirEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(ArtVocal PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ArtVocal
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
