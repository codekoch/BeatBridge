#include "midi/midi_clock.h"

#include <windows.h>
#include <avrt.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>

#include "audio/wasapi_loopback.h"  // nowMs()
#include "midi/midi_out.h"

namespace bb {

MidiClock::~MidiClock() { stop(); }

void MidiClock::start(MidiOut* out, std::function<BeatGrid()> grid) {
    stop();
    out_ = out;
    grid_ = std::move(grid);
    stop_ = false;
    started_ = false;
    resetStats();
    th_ = std::thread([this] { threadMain(); });
}

void MidiClock::stop() {
    stop_ = true;
    if (th_.joinable()) th_.join();
    running_ = false;
}

void MidiClock::toggleFix() { fixRequest_.fetch_add(1); }

double MidiClock::currentBpm() const {
    const double p = curP_.load();
    return p > 0 ? 60000.0 / p : 0.0;
}

void MidiClock::resetStats() {
    sent_ = 0;
    gapMin_ = 1e9;
    gapMax_ = 0.0;
    gapSum_ = 0.0;
    gapSumSq_ = 0.0;
    gapN_ = 0;
    lateMax_ = 0.0;
    lateSum_ = 0.0;
    lateSumSq_ = 0.0;
    lateN_ = 0;
}

MidiClock::Stats MidiClock::stats() const {
    Stats s;
    s.sent = sent_.load();
    const int64_t n = gapN_.load();
    s.expectedGapMs = curP_.load() / 24.0;
    if (n > 0) {
        s.minGapMs = gapMin_.load();
        s.maxGapMs = gapMax_.load();
        s.meanGapMs = gapSum_.load() / n;
        const double var = gapSumSq_.load() / n - s.meanGapMs * s.meanGapMs;
        s.sdGapMs = var > 0 ? std::sqrt(var) : 0.0;
    }
    const int64_t m = lateN_.load();
    if (m > 0) {
        s.meanLateMs = lateSum_.load() / m;
        s.maxLateMs = lateMax_.load();
        const double var = lateSumSq_.load() / m - s.meanLateMs * s.meanLateMs;
        s.sdLateMs = var > 0 ? std::sqrt(var) : 0.0;
    }
    return s;
}

void MidiClock::threadMain() {
    running_ = true;
    timeBeginPeriod(1);
    DWORD taskIndex = 0;
    HANDLE mm = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);
    if (mm) AvSetMmThreadPriority(mm, AVRT_PRIORITY_HIGH);

    double next = 0.0;   // Zeitpunkt des nächsten Impulses (Wanduhr, ohne Versatz)
    int idx = 0;         // laufende Impulsnummer
    double corr = 0.0;   // Korrektur pro Impuls
    double lastSend = 0.0;
    int lastFixReq = fixRequest_.load();

    while (!stop_.load()) {
        const BeatGrid g = grid_ ? grid_() : BeatGrid{};
        const double off = offset_.load();

        // Fixieren / Lösen auf Tastendruck
        const int req = fixRequest_.load();
        if (req != lastFixReq) {
            lastFixReq = req;
            if (fixP_.load() > 0) {
                fixP_ = 0.0;
            } else if (g.periodMs > 0) {
                fixP_ = g.periodMs;
                fix0_ = g.periodMs;
            }
        }

        double P = fixP_.load() > 0 ? fixP_.load() : g.periodMs;
        if (P <= 0) P = 500.0;
        curP_ = P;

        if (!started_.load()) {
            if (!g.locked) {
                Sleep(5);
                continue;
            }
            // Start genau auf einem vorhergesagten Schlag
            double b = g.nextBeatMs;
            const double now = nowMs();
            while (b - off < now + 20.0) b += P;
            next = b;
            idx = 0;
            corr = 0.0;
            started_ = true;
            if (startStop_.load() && out_) out_->send1(0xFA);
        }

        const double target = next - off;
        // Warten: den größten Teil schlafen, die letzte Millisekunde kurz warten
        for (;;) {
            const double now = nowMs();
            const double d = target - now;
            if (d <= 0.05) break;
            if (d > 2.0)
                Sleep(static_cast<DWORD>(d - 1.5));
            else
                YieldProcessor();
            if (stop_.load()) break;
        }
        if (stop_.load()) break;

        if (idx % 24 == 0) {
            corr = 0.0;
            if (g.locked && g.periodMs > 0) {
                // Abweichung des Viertel-Impulses vom vorhergesagten Schlag
                const double k = std::round((next - g.nextBeatMs) / g.periodMs);
                const double beat = g.nextBeatMs + k * g.periodMs;
                double e = beat - next;
                if (fixP_.load() > 0) {
                    // fixiert: nur Drift, höchstens 3 ms pro Viertel, Ausreißer ignorieren
                    if (std::fabs(e) < P / 8.0) {
                        if (std::fabs(e) > 3.0) corr = std::clamp(e * 0.15, -3.0, 3.0) / 24.0;
                        const double f0 = fix0_.load();
                        fixP_ = std::clamp(fixP_.load() + std::clamp(e, -15.0, 15.0) * 0.01, f0 * 0.99, f0 * 1.01);
                    }
                } else {
                    e = std::clamp(e, -P / 4.0, P / 4.0);
                    corr = e * 0.5 / 24.0;
                }
            }
        }

        if (out_) out_->send1(0xF8);
        const double sendAt = nowMs();
        sent_.fetch_add(1);
        // Abweichung vom geplanten Zeitpunkt: der eigentliche Jitter des Sende-Threads
        {
            const double late = sendAt - target;
            lateMax_ = std::max(lateMax_.load(), std::fabs(late));
            lateSum_ = lateSum_.load() + late;
            lateSumSq_ = lateSumSq_.load() + late * late;
            lateN_.fetch_add(1);
        }
        if (lastSend > 0) {
            const double gap = sendAt - lastSend;
            if (gap < 200.0) {  // Ausreißer beim Start/Tempowechsel nicht mitzählen
                gapMin_ = std::min(gapMin_.load(), gap);
                gapMax_ = std::max(gapMax_.load(), gap);
                gapSum_ = gapSum_.load() + gap;
                gapSumSq_ = gapSumSq_.load() + gap * gap;
                gapN_.fetch_add(1);
            }
        }
        lastSend = sendAt;

        ++idx;
        next += P / 24.0 + corr;
        // Wenn die Clock weit hinterherhängt (z. B. nach einem Systemhänger): neu ausrichten
        if (next - off < nowMs() - 100.0) {
            next = nowMs() + off + P / 24.0;
            idx = 0;
        }
    }

    if (started_.load() && startStop_.load() && out_) out_->send1(0xFC);
    started_ = false;
    if (mm) AvRevertMmThreadCharacteristics(mm);
    timeEndPeriod(1);
    running_ = false;
}

}  // namespace bb
