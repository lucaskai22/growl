cmake_minimum_required(VERSION 3.22)

# --- Mac: binario universal (Apple Silicon + Intel) -------------------------
# Debe definirse ANTES de project()
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Arquitecturas de macOS")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Version minima de macOS")

# --- Windows: runtime estatico (el usuario no necesita instalar VC++ Redist) -
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(GrowlKnob VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)

# Copiar el plugin a la carpeta VST3 del sistema tras compilar.
# En Windows requiere ejecutar la terminal como administrador, por eso va apagado.
option(GROWL_COPY_AFTER_BUILD "Copiar el VST3 a la carpeta del sistema al compilar" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(GrowlKnob
    COMPANY_NAME "GrowlLab"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Grwl
    PLUGIN_CODE Gk01
    FORMATS VST3 Standalone
    PRODUCT_NAME "Growl Knob"
    COPY_PLUGIN_AFTER_BUILD ${GROWL_COPY_AFTER_BUILD})

target_sources(GrowlKnob PRIVATE
    PluginProcessor.cpp
    PluginProcessor.h)

target_compile_definitions(GrowlKnob PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(GrowlKnob
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
