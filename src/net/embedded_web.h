// Die Seite beat-visualizer.html, eingebettet in die exe.
//
// Erzeugt beim Bauen aus web/beat-visualizer.html (cmake/embed_file.cmake). Dadurch ist
// BeatBridge.exe eine einzige Datei, die sich ohne Beiwerk weitergeben laesst. Liegt eine
// web/beat-visualizer.html neben der exe, hat die Vorrang – so laesst sich die Seite
// weiter bearbeiten, ohne neu zu bauen.
#pragma once

namespace bb {

extern const unsigned char kWebPage[];
extern const unsigned long kWebPageLen;

}  // namespace bb
