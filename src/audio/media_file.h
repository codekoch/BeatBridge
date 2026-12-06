// Liest beliebige Audiodateien, die Windows selbst dekodieren kann (MP3, M4A/AAC, WMA,
// FLAC, auch WAV), über die Media Foundation des Systems.
//
// Warum nicht ein eingebauter Decoder: Die Media Foundation gehört zu Windows, es kommt
// also kein fremder Code und keine weitere Lizenz ins Projekt. Gelinkt wird sie nur vom
// Messwerkzeug bb_offline, nicht von BeatBridge.exe – die nimmt ihr Signal vom Loopback.
#pragma once
#include <string>

#include "audio/wav_file.h"

namespace bb {

// Dekodiert die Datei nach Mono-Gleitkomma (Mix der ersten zwei Kanäle, wie readWav).
bool readMedia(const std::string& path, WavData& out, std::string& err);

// WAV über readWav, alles andere über die Media Foundation.
bool readAudio(const std::string& path, WavData& out, std::string& err);

}  // namespace bb
