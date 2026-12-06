# BeatBridge – Stufe 1: zeitkritischer Teil nativ (Windows, x64, MSVC)
cmake_minimum_required(VERSION 3.20)
project(BeatBridge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT MSVC)
  message(FATAL_ERROR "BeatBridge ist auf MSVC (Visual Studio Build Tools, x64) ausgelegt.")
endif()

# Statische Laufzeit: eine einzelne exe ohne Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus /fp:fast /EHsc)
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
else()
  add_compile_options(/O2 /GL)
  add_link_options(/LTCG)
endif()

# ---- DSP-Bibliothek: identisch in der exe und im Offline-Test ----
add_library(bbdsp STATIC
  src/dsp/fft.cpp
  src/dsp/odf_core.cpp
  src/dsp/chroma_core.cpp
  src/dsp/spectrum_analyser.cpp
  src/dsp/beat_tracker.cpp
  src/dsp/instruments.cpp
  src/dsp/sections.cpp
  src/dsp/key_detector.cpp
  src/dsp/analyzer.cpp
  src/audio/wav_file.cpp
)
target_include_directories(bbdsp PUBLIC src)

# ---- Die Seite in die exe einbetten ----
# Damit ist BeatBridge.exe eine einzige Datei, die sich weitergeben laesst. Liegt eine
# web/beat-visualizer.html neben der exe, hat die Vorrang - so laesst sich die Seite
# weiter bearbeiten, ohne neu zu bauen.
set(SEITE ${CMAKE_CURRENT_SOURCE_DIR}/web/beat-visualizer.html)
set(SEITE_CPP ${CMAKE_CURRENT_BINARY_DIR}/generated/web_page.cpp)
add_custom_command(
  OUTPUT ${SEITE_CPP}
  COMMAND ${CMAKE_COMMAND} -DIN=${SEITE} -DOUT=${SEITE_CPP} -DNAME=kWebPage
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_file.cmake
  DEPENDS ${SEITE} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_file.cmake
  COMMENT "Bette beat-visualizer.html in die exe ein"
  VERBATIM
)

# ---- BeatBridge.exe: Loopback + MIDI-Clock + HTTP/WebSocket-Server ----
add_executable(BeatBridge
  ${SEITE_CPP}
  src/app/main.cpp
  src/app/config.cpp
  src/audio/wasapi_loopback.cpp
  src/midi/midi_out.cpp
  src/midi/midi_clock.cpp
  src/net/sha1_base64.cpp
  src/net/ws_server.cpp
)
target_link_libraries(BeatBridge PRIVATE bbdsp ole32 avrt winmm ws2_32)

# ---- Offline-Messprogramm (Pflicht vor jeder Analyse-Aenderung) ----
# Liest ueber die Media Foundation des Systems auch MP3/M4A/WMA/FLAC. Die gehoert zu
# Windows, es kommt also kein fremder Code und keine weitere Lizenz ins Projekt.
# BeatBridge.exe braucht das nicht: Sie nimmt ihr Signal vom Loopback.
add_executable(bb_offline src/tools/offline_test.cpp src/audio/media_file.cpp)
target_link_libraries(bb_offline PRIVATE bbdsp ole32 mfplat mfreadwrite mfuuid)

# ---- Testsignal-Generator (wie der Demo-Beat der HTML-Version) ----
add_executable(bb_gensignal src/tools/gen_testsignal.cpp)
target_link_libraries(bb_gensignal PRIVATE bbdsp)
