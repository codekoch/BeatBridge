// Einfacher WAV-Leser und -Schreiber für die Offline-Messungen.
// Unterstützt PCM 16/24/32 Bit und 32-Bit-Gleitkomma, auch WAVE_FORMAT_EXTENSIBLE.
#pragma once
#include <cstdio>
#include <string>
#include <vector>

namespace bb {

struct WavData {
    std::vector<float> mono;  // Mono-Mix der ersten zwei Kanäle, wie in der HTML-Version
    double sampleRate = 0;
    int channels = 0;
    int bits = 0;
};

bool readWav(const std::string& path, WavData& out, std::string& err);
bool writeWav16(const std::string& path, const std::vector<float>& mono, double sampleRate, std::string& err);

// Laufender Schreiber: haengt den Mitschnitt blockweise an die Datei an, statt ihn im
// Speicher zu sammeln. Gebraucht fuer Messreihen ueber mehrere Lieder - eine ganze
// Playlist dauert eine halbe Stunde, als RAM-Puffer waeren das mehrere hundert MB.
// Die Laengenfelder im Kopf traegt flush() nach, damit die Datei schon waehrend der
// Aufnahme lesbar ist.
class WavWriter {
 public:
    WavWriter() = default;
    ~WavWriter();
    WavWriter(const WavWriter&) = delete;
    WavWriter& operator=(const WavWriter&) = delete;

    bool open(const std::string& path, double sampleRate, std::string& err);
    void write(const float* mono, size_t n);  // 16 Bit, Mono; Kopf bleibt unberuehrt
    bool flush(std::string& err);             // Laengen nachtragen, Datei bleibt offen
    void close();
    bool offen() const { return f_ != nullptr; }
    double seconds() const { return sr_ > 0 ? static_cast<double>(samples_) / sr_ : 0.0; }

 private:
    std::FILE* f_ = nullptr;
    double sr_ = 0;
    size_t samples_ = 0;
};

}  // namespace bb
