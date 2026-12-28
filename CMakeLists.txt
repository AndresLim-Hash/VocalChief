cmake_minimum_required(VERSION 3.22)

# macOS: binario universal (Apple Silicon + Intel) desde macOS 11. Debe ir antes de project().
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(VocalChief VERSION 0.14.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Runtime estático en Windows: los binarios no dependen de las DLL de Visual C++ (como apeSCape).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(VC_ASAN "Compilar con AddressSanitizer (carpeta de build aparte)" OFF)
if(VC_ASAN AND MSVC)
    add_compile_options(/fsanitize=address /Zi /Oy-)
    add_link_options(/DEBUG /INCREMENTAL:NO)
endif()

add_subdirectory(external/JUCE)
add_subdirectory(external/clap-juce-extensions EXCLUDE_FROM_ALL)

# --- Núcleo: C++20 sin JUCE (D-031).
add_library(vc_core INTERFACE)
target_include_directories(vc_core INTERFACE src)
# Signalsmith Stretch 1.4.0 + Linear 0.6.4 (MIT, copia publicada en external/): shifter STUDIO (PoC-4).
target_include_directories(vc_core SYSTEM INTERFACE external/signalsmith-stretch-1.4.0 external/signalsmith-linear-0.6.4/include)

# --- Plugin
if(APPLE)
    set(VC_FORMATS VST3 AU Standalone)
else()
    set(VC_FORMATS VST3 Standalone)
endif()

juce_add_plugin(VocalChief
    COMPANY_NAME "Blackpanda"
    BUNDLE_ID com.blackpanda.vocalchief
    PLUGIN_MANUFACTURER_CODE Bpnd
    PLUGIN_CODE Vchf
    FORMATS ${VC_FORMATS}
    PRODUCT_NAME "VocalChief"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx "Pitch Shift"
    AU_MAIN_TYPE kAudioUnitType_MusicEffect   # aumf: efecto controlado por MIDI (D-039)
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(VC_PLUGIN_SOURCES
    src/plugin/PluginProcessor.cpp
    src/plugin/TrackMode.cpp
    src/plugin/HarmonyBook.cpp
    src/link/MasterLink.cpp
    src/ui/Help.cpp
    src/ui/NoteEditor.cpp
    src/ui/ChordPanel.cpp
    src/ui/OptionsPanel.cpp
    src/ui/VoiceMap.cpp
    src/ui/CharacterPanel.cpp
    src/plugin/Presets.cpp
    src/plugin/Reference.cpp
    src/ui/ReferencePanel.cpp
    src/ui/PluginEditor.cpp)

set(VC_JUCE_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0   # solo notas: sin miles de parámetros de CC
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(WIN32)
    list(APPEND VC_JUCE_DEFS JUCE_ASIO=1) # interfaces con ASIO en la versión independiente (RF-HOST-06); cabecera incluida en JUCE
endif()

target_sources(VocalChief PRIVATE ${VC_PLUGIN_SOURCES})
target_compile_options(VocalChief PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(VocalChief PUBLIC ${VC_JUCE_DEFS})
target_link_libraries(VocalChief
    PRIVATE
        vc_core
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# CLAP mediante el adaptador de la comunidad (JUCE 9.0.4 no trae CLAP propio).
clap_juce_extensions_plugin(TARGET VocalChief
    CLAP_ID "com.blackpanda.vocalchief"
    CLAP_FEATURES audio-effect pitch-shifter mono stereo)

# La guía que abre el botón ? (docs/manual/construir.py). Se copia en cada compilación: puede cambiar sin que cambie el plugin.
foreach(par "VST3|../Resources" "Standalone|Manual")
    string(REPLACE "|" ";" par "${par}")
    list(GET par 0 fmt)
    list(GET par 1 sitio)
    set(sitio "$<TARGET_FILE_DIR:VocalChief_${fmt}>/${sitio}")
    add_custom_target(VcManual_${fmt} ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${sitio}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/docs/manual/VocalChief-Guia.pdf" "${sitio}")
    add_dependencies(VcManual_${fmt} VocalChief_${fmt})
endforeach()

# --- Pruebas de host: el plugin real sometido a lo que hacen los DAW (patrón de apeSCape, D-041).
juce_add_console_app(VcHostTests PRODUCT_NAME "VcHostTests")
target_sources(VcHostTests PRIVATE tests/HostTests.cpp ${VC_PLUGIN_SOURCES})
target_compile_options(VcHostTests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(VcHostTests PRIVATE ${VC_JUCE_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX MASTERLINK_FIRST_PORT=47900
    JucePlugin_Name="VocalChief" JucePlugin_VersionString="${PROJECT_VERSION}")
target_link_libraries(VcHostTests
    PRIVATE
        vc_core
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

enable_testing()
add_test(NAME host COMMAND VcHostTests)

# --- PoC-1/2/3: detector de F0, notas y PSOLA sobre voz sintética (núcleo sin JUCE).
add_executable(VcPocVoice tests/poc/PocVoice.cpp)
target_link_libraries(VcPocVoice PRIVATE vc_core)
target_compile_options(VcPocVoice PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4>)

# --- PoC-1/2/3 con voz real anotada (Vocadito, Dagstuhl): datos en data/, fuera de git.
add_executable(VcPocReal tests/poc/PocReal.cpp)
target_link_libraries(VcPocReal PRIVATE vc_core)
target_compile_options(VcPocReal PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)

# PoC-6: motor armónico (criterios 2 y 3, RNF-07). También es la primera prueba del núcleo de armonía (CoreTests).
add_executable(VcPocHarmony tests/poc/PocHarmony.cpp)
target_link_libraries(VcPocHarmony PRIVATE vc_core)
target_compile_options(VcPocHarmony PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)
add_test(NAME harmony COMMAND VcPocHarmony)

# PoC-5: acordes y tonalidad desde audio.
add_executable(VcPocChords tests/poc/PocChords.cpp)
target_link_libraries(VcPocChords PRIVATE vc_core)
target_compile_options(VcPocChords PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)

# PoC-7: F0 de los datos de entrenamiento de voz, con el detector del plugin.
add_executable(VcF0Export tests/poc/F0Export.cpp)
target_link_libraries(VcF0Export PRIVATE vc_core)
target_compile_options(VcF0Export PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)


# Respiraciones y confianza de las notas: datos para calibrarlas.
add_executable(VcPocNoise tests/poc/PocNoise.cpp)
target_link_libraries(VcPocNoise PRIVATE vc_core)
target_compile_options(VcPocNoise PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)

# Programa independiente: tiempos de los sistemas de audio.
juce_add_console_app(VcPocDevices PRODUCT_NAME "VcPocDevices")
target_sources(VcPocDevices PRIVATE tests/poc/PocDevices.cpp)
target_compile_definitions(VcPocDevices PRIVATE JUCE_ASIO=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(VcPocDevices PRIVATE juce::juce_audio_devices juce::juce_recommended_config_flags)
target_compile_options(VcPocDevices PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# PoC-7: HQ de la PoC-4 sobre los mismos fragmentos que CLONE (tools/ml/compare_clone.py).
add_executable(VcHqRender tests/poc/HqRender.cpp)
target_link_libraries(VcHqRender PRIVATE vc_core)
target_compile_options(VcHqRender PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)

# PoC-8: modelos con ONNX Runtime en CPU. Solo si está la descarga oficial (fuera de git); el plugin no lo enlaza (D-040).
set(VC_ORT "${CMAKE_SOURCE_DIR}/data/onnxruntime/onnxruntime-win-x64-1.32.0")
if(WIN32 AND EXISTS "${VC_ORT}/lib/onnxruntime.lib")
    add_executable(VcPocRuntime tests/poc/PocRuntime.cpp)
    target_include_directories(VcPocRuntime SYSTEM PRIVATE "${VC_ORT}/include")
    target_link_libraries(VcPocRuntime PRIVATE vc_core "${VC_ORT}/lib/onnxruntime.lib" winmm psapi)
    target_compile_options(VcPocRuntime PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS>)
    # Windows trae su propia onnxruntime.dll, más antigua: la nuestra tiene que ir junto al ejecutable.
    add_custom_command(TARGET VcPocRuntime POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${VC_ORT}/lib/onnxruntime.dll" "$<TARGET_FILE_DIR:VcPocRuntime>")
endif()
