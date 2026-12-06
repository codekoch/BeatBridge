// MIDI-Clock in einem eigenen Thread: 24 Impulse (0xF8) pro Viertelnote.
//
// Anders als die Browser-Version, die Impulse mit Zeitstempel 500 ms im Voraus an
// das Betriebssystem übergibt, wird hier jeder Impuls im richtigen Augenblick
// gesendet: MMCSS "Pro Audio", QPC-Zeitbasis, timeBeginPeriod(1), Schlafen bis kurz
// vor dem Zeitpunkt und dann kurzes Warten. Dadurch hängt die Clock nicht an der
// Grafiklast.
//
// Die Phase wird bei jedem 24. Impuls gegen den vorhergesagten Schlag geregelt und
// die Korrektur auf die folgenden 24 Impulse verteilt (Faktor 0,5, begrenzt auf
// +-1/4 Periode) – wie in der HTML-Version.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>

namespace bb {

class MidiOut;

struct BeatGrid {
    bool locked = false;
    double periodMs = 500.0;   // Schlagabstand des Taktgebers
    double nextBeatMs = 0.0;   // nächster vorhergesagter Schlag (Wanduhr)
};

class MidiClock {
public:
    ~MidiClock();

    void start(MidiOut* out, std::function<BeatGrid()> grid);
    void stop();  // sendet 0xFC, wenn vorher 0xFA gesendet wurde
    bool running() const { return running_.load(); }
    bool started() const { return started_.load(); }

    void setOffsetMs(double ms) { offset_ = ms; }
    double offsetMs() const { return offset_.load(); }
    void setSendStartStop(bool on) { startStop_ = on; }

    // Fixieren: Tempo festhalten, nur Drift ausgleichen
    void toggleFix();
    bool fixed() const { return fixP_.load() > 0; }
    double currentBpm() const;

    struct Stats {
        int64_t sent = 0;
        double expectedGapMs = 0;
        // Abstand zwischen zwei gesendeten Impulsen (enthält auch die gewollte Phasenregelung)
        double minGapMs = 0, maxGapMs = 0, meanGapMs = 0, sdGapMs = 0;
        // Abweichung vom geplanten Sendezeitpunkt – das ist der Jitter des Sende-Threads
        double meanLateMs = 0, maxLateMs = 0, sdLateMs = 0;
    };
    Stats stats() const;
    void resetStats();

private:
    void threadMain();

    std::thread th_;
    MidiOut* out_ = nullptr;
    std::function<BeatGrid()> grid_;
    std::atomic<bool> stop_{false}, running_{false}, started_{false}, startStop_{true};
    std::atomic<double> offset_{0.0}, fixP_{0.0}, fix0_{0.0}, curP_{500.0};
    std::atomic<int> fixRequest_{0};

    // Statistik (nur vom Clock-Thread geschrieben, von anderen gelesen)
    std::atomic<int64_t> sent_{0};
    std::atomic<double> gapMin_{1e9}, gapMax_{0.0}, gapSum_{0.0}, gapSumSq_{0.0};
    std::atomic<int64_t> gapN_{0};
    std::atomic<double> lateMax_{0.0}, lateSum_{0.0}, lateSumSq_{0.0};
    std::atomic<int64_t> lateN_{0};
};

}  // namespace bb
