cmake_minimum_required(VERSION 3.22)

# Versión mínima de macOS (High Sierra). Tiene que ir ANTES de project() para que se aplique.
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Versión mínima de macOS")

project(TheHole VERSION 0.18.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: el runtime de C++ va dentro (no hace falta instalar Visual C++ Redistributable)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE se descarga solo al configurar. Para usar una copia local: -DFETCHCONTENT_SOURCE_DIR_JUCE=/ruta/a/JUCE
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(TH_FORMATS Standalone VST3)
if(APPLE)
    list(APPEND TH_FORMATS AU)
endif()

juce_add_plugin(TheHole
    PRODUCT_NAME "The Hole"
    COMPANY_NAME "Javhastudios"
    BUNDLE_ID "com.javhastudios.thehole"
    PLUGIN_MANUFACTURER_CODE Javh
    PLUGIN_CODE ThHo
    FORMATS ${TH_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "The Hole usa la entrada de audio para crear la reverb."
    VST3_CATEGORIES Fx Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect)

set(TH_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ui/Theme.cpp)

# Fuentes de la interfaz (licencia OFL, ver Fuentes/LICENCIAS-OFL.txt; Javha Matriz es propia, ver Fuentes/LICENCIA-JavhaMatriz.txt)
juce_add_binary_data(HoleFonts HEADER_NAME HoleFonts.h NAMESPACE HoleFonts SOURCES
    Fuentes/Inter-Regular.ttf Fuentes/Inter-Medium.ttf Fuentes/JetBrainsMono-Regular.ttf Fuentes/CormorantGaramond-Medium.ttf
    Fuentes/JavhaMatriz-Regular.ttf)
set_target_properties(HoleFonts PROPERTIES POSITION_INDEPENDENT_CODE TRUE)


target_sources(TheHole PRIVATE ${TH_SOURCES})
target_include_directories(TheHole PRIVATE Source)
target_compile_definitions(TheHole PUBLIC
    TH_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(TheHole
    PRIVATE HoleFonts juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Textos con acentos: en Windows hay que compilar como UTF-8
if(MSVC)
    target_compile_options(TheHole PRIVATE /utf-8)
endif()

# Prueba del motor sin JUCE
add_executable(engine_test EXCLUDE_FROM_ALL tests/engine_test.cpp)
target_include_directories(engine_test PRIVATE Source)

# Prueba del plugin completo, con capturas
juce_add_console_app(th_smoke PRODUCT_NAME "th_smoke")
set_target_properties(th_smoke PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(th_smoke PRIVATE tests/smoke.cpp ${TH_SOURCES})
target_include_directories(th_smoke PRIVATE Source)
target_compile_definitions(th_smoke PRIVATE JucePlugin_Name="The Hole" TH_VERSION="${PROJECT_VERSION}" JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(th_smoke PRIVATE HoleFonts juce::juce_audio_utils juce::juce_recommended_config_flags)
