# Macht aus einer Datei eine C++-Quelldatei mit dem Inhalt als Byte-Array.
#
# Damit steckt die Seite beat-visualizer.html in der exe und die Anwendung ist eine
# einzige Datei, die sich weitergeben laesst. Bewusst reines CMake: kein zusaetzliches
# Werkzeug, keine Abhaengigkeit von Python oder einem Ressourcen-Compiler - das laeuft
# spaeter genauso unter Linux.
#
# Aufruf: cmake -DIN=<datei> -DOUT=<datei.cpp> -DNAME=<bezeichner> -P embed_file.cmake

if(NOT DEFINED IN OR NOT DEFINED OUT OR NOT DEFINED NAME)
  message(FATAL_ERROR "embed_file.cmake braucht IN, OUT und NAME")
endif()

file(READ "${IN}" inhalt HEX)
string(LENGTH "${inhalt}" hexlen)
math(EXPR laenge "${hexlen} / 2")

# "61626364" -> "0x61,0x62,0x63,0x64,"
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${inhalt}")
# Alle 12 Bytes eine neue Zeile, sonst entstuende eine einzige Zeile von ueber 800 kB.
# Die Wiederholung ist ausgeschrieben: CMakes Regex kennt kein {n}.
string(REGEX REPLACE "(0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,)" "\\1\n" bytes "${bytes}")

get_filename_component(quelle "${IN}" NAME)
file(WRITE "${OUT}"
"// Erzeugt von cmake/embed_file.cmake aus ${quelle} - nicht von Hand aendern.\n"
"namespace bb {\n"
"extern const unsigned char ${NAME}[];\n"
"extern const unsigned long ${NAME}Len;\n"
"const unsigned char ${NAME}[] = {\n"
"${bytes}\n"
"};\n"
"const unsigned long ${NAME}Len = ${laenge}UL;\n"
"}  // namespace bb\n")

message(STATUS "Eingebettet: ${quelle} (${laenge} Bytes) -> ${OUT}")
