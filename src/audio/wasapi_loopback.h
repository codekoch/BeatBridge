// WASAPI-Loopback-Aufnahme des Standard-Wiedergabegeräts (Shared Mode).
// Kein virtuelles Kabel nötig; die Abtastrate des Geräts wird übernommen.
//
// Windows-Eigenheiten, die hier behandelt werden:
//   - Bei Stille kommen keine Pakete. Damit die Zeitachse der Analyse weiterläuft,
//     werden Nullwerte eingeschoben (sonst würde der Taktgeber "stehen bleiben").
//   - Jedes Paket bringt einen QPC-Zeitstempel mit. Daraus wird der Versatz
//     zwischen Audiozeit und Wanduhr laufend nachgeführt.
//   - Gerätewechsel oder ein anderes Programm im Exclusive Mode werden gemeldet.
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <thread>

namespace bb {

// Millisekunden der QPC-Uhr (gleiche Zeitbasis wie die Analyse und die MIDI-Clock)
double nowMs();

class WasapiLoopback {
public:
    ~WasapiLoopback();

    // Rückruf aus dem Aufnahme-Thread: Mono-Mix der ersten zwei Kanäle.
    // wallMsOfLastSample = Wanduhrzeit des letzten Samples im Block (aus QPC),
    // oder 0, wenn der Block eingeschobene Stille ist.
    std::function<void(const float* mono, int frames, double wallMsOfLastSample)> onAudio;
    // Statusmeldungen (Gerätename, Fehler, Neuöffnen)
    std::function<void(const std::string&)> onStatus;
    // Wird gerufen, sobald das Geräteformat bekannt ist – noch vor dem ersten Audioblock
    std::function<void(double sampleRate, int channels)> onFormat;

    bool start(std::string& err);
    void stop();

    double sampleRate() const { return sr_; }
    int channels() const { return ch_; }
    std::string deviceName() const { return device_; }
    bool running() const { return running_.load(); }
    double lastLevel() const { return level_.load(); }

private:
    void threadMain();
    bool openStream(std::string& err);
    void closeStream();

    std::thread th_;
    std::atomic<bool> stop_{false}, running_{false};
    std::atomic<double> level_{0.0};
    double sr_ = 48000.0;
    int ch_ = 2;
    std::string device_;

    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace bb
