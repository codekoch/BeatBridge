// Testsignal-Generator: erzeugt denselben Beat wie der Demo-Beat der HTML-Version
// (124 BPM, Strophe/Refrain alle 8 Takte, Kick-Pausen) als WAV-Datei und schreibt
// die bekannten Zeitpunkte (Schläge, Kick, Clap, Hi-Hat, Abschnitte) daneben.
//
// Die Klangerzeugung ist der Web-Audio-Kette der Seite nachgebaut:
//   Kick   – Sinus 150 Hz -> 42 Hz (exponentiell in 0,12 s), Pegel 1 -> 0,001 in 0,4 s
//   Clap   – Rauschen, Bandpass 1800 Hz, 0,18 s
//   Hi-Hat – Rauschen, Hochpass 7000 Hz, 0,05 s
//   Bass   – Sägezahn (PolyBLEP), Tiefpass mit fallender Grenzfrequenz
//   Arpeggio – Dreieck, Tiefpass 4000 Hz
// Die Filter folgen den Formeln der Web-Audio-Spezifikation (Q = 1; bei Tief- und
// Hochpass wird Q wie dort in Dezibel gelesen).
//
// Mit --echt [koerper] [klick] bekommen Snare und Kick realistischere Anteile:
//   Snare-Koerper – Fellresonanz 185/245 Hz, 0,09 s (Standard 0,35)
//   Kick-Klick    – Beater, Hochpass 1800 Hz, 0,006 s (Standard 0,25)
// Damit laesst sich pruefen, ob die Trennung Kick/Snare auch dann traegt, wenn die
// Snare eigenen Koerper hat - am koerperlosen Rauschimpuls ist sie zu leicht.
//
// Aufruf: bb_gensignal <ausgabe.wav> [Takte] [Abtastrate] [Pegel] [--echt [k] [kl]]
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "audio/wav_file.h"

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Lcg {
    uint32_t s = 123456789u;
    double next() {  // gleichverteilt -1..1, feste Folge für wiederholbare Messungen
        s = s * 1664525u + 1013904223u;
        return (s >> 8) / 8388608.0 - 1.0;
    }
};

// Biquad nach den Formeln der Web-Audio-Spezifikation
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    void lowpass(double f0, double sr, double qDb) {
        const double w0 = 2 * kPi * f0 / sr, q = std::pow(10.0, qDb / 20.0);
        const double alpha = std::sin(w0) / (2 * q), c = std::cos(w0);
        const double a0 = 1 + alpha;
        b0 = (1 - c) / 2 / a0;
        b1 = (1 - c) / a0;
        b2 = b0;
        a1 = -2 * c / a0;
        a2 = (1 - alpha) / a0;
    }
    void highpass(double f0, double sr, double qDb) {
        const double w0 = 2 * kPi * f0 / sr, q = std::pow(10.0, qDb / 20.0);
        const double alpha = std::sin(w0) / (2 * q), c = std::cos(w0);
        const double a0 = 1 + alpha;
        b0 = (1 + c) / 2 / a0;
        b1 = -(1 + c) / a0;
        b2 = b0;
        a1 = -2 * c / a0;
        a2 = (1 - alpha) / a0;
    }
    void bandpass(double f0, double sr, double q) {
        const double w0 = 2 * kPi * f0 / sr;
        const double alpha = std::sin(w0) / (2 * q), c = std::cos(w0);
        const double a0 = 1 + alpha;
        b0 = alpha / a0;
        b1 = 0;
        b2 = -alpha / a0;
        a1 = -2 * c / a0;
        a2 = (1 - alpha) / a0;
    }
    double run(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return y;
    }
};

// Exponentielle Rampe wie exponentialRampToValueAtTime
double expRamp(double v0, double v1, double frac) {
    if (frac <= 0) return v0;
    if (frac >= 1) return v1;
    return v0 * std::pow(v1 / v0, frac);
}

// PolyBLEP-Sägezahn: begrenzt das Aliasing, das ein naiver Sägezahn hätte
double polyBlepSaw(double phase, double inc) {
    double v = 2.0 * phase - 1.0;
    if (phase < inc) {
        const double t = phase / inc;
        v -= t + t - t * t - 1.0;
    } else if (phase > 1.0 - inc) {
        const double t = (phase - 1.0) / inc;
        v -= t * t + t + t + 1.0;
    }
    return v;
}

class Mix {
public:
    Mix(double sr, double seconds) : sr_(sr), buf_(static_cast<size_t>(sr * seconds), 0.0f) {}

    void add(double t, double v) {
        const long long i = static_cast<long long>(std::llround(t * sr_));
        if (i >= 0 && i < static_cast<long long>(buf_.size())) buf_[static_cast<size_t>(i)] += static_cast<float>(v);
    }
    double sr() const { return sr_; }
    size_t size() const { return buf_.size(); }
    std::vector<float>& data() { return buf_; }

private:
    double sr_;
    std::vector<float> buf_;
};

void kick(Mix& m, double t) {
    const double dur = 0.45, sr = m.sr();
    double ph = 0;
    for (int i = 0; i < static_cast<int>(dur * sr); ++i) {
        const double tt = i / sr;
        const double f = expRamp(150.0, 42.0, tt / 0.12);
        const double g = expRamp(1.0, 0.001, tt / 0.4);
        ph += f / sr;
        m.add(t + tt, std::sin(2 * kPi * ph) * g);
    }
}

void noiseHit(Mix& m, double t, double dur, bool highpassType, double f, double vol, const std::vector<double>& nz) {
    const double sr = m.sr();
    Biquad bq;
    if (highpassType)
        bq.highpass(f, sr, 1.0);
    else
        bq.bandpass(f, sr, 1.0);
    const int n = static_cast<int>((dur + 0.02) * sr);
    for (int i = 0; i < n && i < static_cast<int>(nz.size()); ++i) {
        const double tt = i / sr;
        const double g = expRamp(vol, 0.001, tt / dur);
        m.add(t + tt, bq.run(nz[static_cast<size_t>(i)]) * g);
    }
}

// Beater-Klick einer echten Kick: ein kurzer, hochpassgefilterter Rauschimpuls.
// Ohne ihn hat die synthetische Kick im Band 1,5-5 kHz nur Spektralleckage des
// Analysefensters; eine echte hat dort auch Klanginhalt.
void kickKlick(Mix& m, double t, double vol, const std::vector<double>& nz) {
    const double sr = m.sr(), dur = 0.006;
    Biquad bq;
    bq.highpass(1800.0, sr, 1.0);
    const int n = static_cast<int>((dur + 0.004) * sr);
    for (int i = 0; i < n && i < static_cast<int>(nz.size()); ++i) {
        const double tt = i / sr;
        m.add(t + tt, bq.run(nz[static_cast<size_t>(i)]) * expRamp(vol, 0.001, tt / dur));
    }
}

// Koerper einer echten Snare: die Fellresonanz, zwei abklingende Sinus bei 185 und
// 245 Hz. Genau dieser Anteil liegt im Koerperband 150-400 Hz, mit dem die Trennung
// Kick/Snare arbeitet - er ist also der harte Pruefstein fuer das Kriterium.
void snareKoerper(Mix& m, double t, double vol) {
    const double sr = m.sr(), dur = 0.09;
    const double f1 = 185.0, f2 = 245.0;
    double p1 = 0, p2 = 0;
    for (int i = 0; i < static_cast<int>(dur * sr); ++i) {
        const double tt = i / sr;
        const double g = expRamp(vol, 0.001, tt / dur);
        p1 += f1 / sr;
        p2 += f2 / sr;
        m.add(t + tt, (std::sin(2 * kPi * p1) * 0.6 + std::sin(2 * kPi * p2) * 0.4) * g);
    }
}

void tone(Mix& m, double t, double f, bool triangle, double vol, double dur, double cut) {
    const double sr = m.sr();
    Biquad bq;
    double ph = 0;
    const double inc = f / sr;
    const int n = static_cast<int>((dur + 0.02) * sr);
    const double cutEnd = std::max(100.0, cut * 0.15);
    for (int i = 0; i < n; ++i) {
        const double tt = i / sr;
        const double g = expRamp(vol, 0.001, tt / dur);
        const double fc = expRamp(cut, cutEnd, tt / dur);
        bq.lowpass(std::min(fc, sr * 0.45), sr, 1.0);
        double x;
        if (triangle)
            x = 4.0 * std::fabs(ph - 0.5) - 1.0;  // Dreieck (oberwellenarm, Aliasing vernachlässigbar)
        else
            x = polyBlepSaw(ph, inc);
        ph += inc;
        if (ph >= 1.0) ph -= 1.0;
        m.add(t + tt, bq.run(x) * g);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "testbeat.wav";
    const int bars = argc > 2 ? std::atoi(argv[2]) : 32;
    const double sr = argc > 3 ? std::atof(argv[3]) : 48000.0;
    // Ausgangspegel: 0,7 wie der Gain-Knoten der Seite; kleiner für leise Hörtests
    const double gain = argc > 4 ? std::atof(argv[4]) : 0.7;
    // Realistischere Klaenge: Kick mit Beater-Klick, Snare mit Fellresonanz. Die Anteile
    // sind einstellbar, damit sich messen laesst, ab welchem Koerper die Trennung kippt.
    //   --echt [koerperanteil] [klickanteil]
    double koerperVol = 0.0, klickVol = 0.0;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--echt") {
            koerperVol = (i + 1 < argc && argv[i + 1][0] != '-') ? std::atof(argv[i + 1]) : 0.35;
            klickVol = (i + 2 < argc && argv[i + 2][0] != '-') ? std::atof(argv[i + 2]) : 0.25;
            break;
        }
    }

    const double bpm = 124.0;
    const double step = 60.0 / bpm / 4.0;  // Sechzehntel
    const double t0 = 0.5;                 // halbe Sekunde Stille am Anfang
    const int steps = bars * 16;
    const double total = t0 + steps * step + 1.0;

    Mix mix(sr, total);

    // Rauschpuffer wie in der HTML-Version: 0,5 s, bei jedem Anschlag von vorn
    std::vector<double> nz(static_cast<size_t>(sr * 0.5));
    Lcg rng;
    for (auto& x : nz) x = rng.next();

    std::vector<double> beats, kicks, claps, hats, sections, changes;
    bool prevNoKick = false;
    bool first = true;
    const double bassNotes[4] = {82.4, 82.4, 98.0, 73.4};
    const double arp[6] = {329.6, 392.0, 440.0, 493.9, 587.3, 659.3};

    for (int i = 0; i < steps; ++i) {
        const double t = t0 + i * step;
        const int s = i % 16, bar = i / 16;
        const bool chorus = (bar / 8) % 2 == 1;
        if (s == 0 && bar % 8 == 0) sections.push_back(t);
        if (s % 4 == 0) beats.push_back(t);
        const bool noKick = chorus ? (bar % 8 == 4 || bar % 8 == 5) : (bar % 8 >= 6);
        // Jeder Beginn und jedes Ende einer Kick-Pause ist ein hörbarer Strukturwechsel
        // (Break bzw. Drop) und damit ein berechtigter Auslöser der Abschnittserkennung
        if (!first && noKick != prevNoKick) changes.push_back(t);
        prevNoKick = noKick;
        first = false;
        if (s % 4 == 0 && !noKick) {
            kick(mix, t);
            if (klickVol > 0.0) kickKlick(mix, t, klickVol, nz);
            kicks.push_back(t);
        }
        if (chorus && (s == 4 || s == 12)) {
            noiseHit(mix, t, 0.18, false, 1800.0, 0.45, nz);
            if (koerperVol > 0.0) snareKoerper(mix, t, koerperVol);
            claps.push_back(t);
        }
        if (s % 2 == 1) {
            noiseHit(mix, t, 0.05, true, 7000.0, chorus ? 0.22 : 0.08, nz);
            hats.push_back(t);
        }
        if (s % 4 == 2) tone(mix, t, bassNotes[bar % 4], false, chorus ? 0.3 : 0.2, step * 1.9, chorus ? 1400.0 : 700.0);
        if (chorus) tone(mix, t, arp[static_cast<size_t>((i * 5 + bar) % 6)] * (s % 3 == 0 ? 2.0 : 1.0), true, 0.08, step * 1.5, 4000.0);
    }

    for (auto& v : mix.data()) v = static_cast<float>(v * gain);

    double peak = 0;
    for (float v : mix.data()) peak = std::max(peak, static_cast<double>(std::fabs(v)));

    std::string err;
    if (!bb::writeWav16(out, mix.data(), sr, err)) {
        std::printf("Fehler: %s\n", err.c_str());
        return 1;
    }

    const std::string meta = out.substr(0, out.find_last_of('.')) + ".truth.txt";
    FILE* f = nullptr;
    if (fopen_s(&f, meta.c_str(), "wb") != 0 || !f) {
        std::printf("Fehler: Begleitdatei %s nicht schreibbar\n", meta.c_str());
        return 1;
    }
    std::fprintf(f, "# Bekannte Zeitpunkte des Testsignals (Sekunden)\n");
    std::fprintf(f, "bpm %.4f\n", bpm);
    std::fprintf(f, "key e-Moll\n");       // Tonvorrat E G A B D, Bass E E G D
    std::fprintf(f, "keyindex %d\n", 16);  // 12 + 4 = e-Moll
    for (double t : beats) std::fprintf(f, "beat %.6f\n", t);
    for (double t : kicks) std::fprintf(f, "kick %.6f\n", t);
    for (double t : claps) std::fprintf(f, "clap %.6f\n", t);
    for (double t : hats) std::fprintf(f, "hat %.6f\n", t);
    for (double t : sections) std::fprintf(f, "section %.6f\n", t);
    for (double t : changes) std::fprintf(f, "change %.6f\n", t);
    std::fclose(f);

    std::printf("Testsignal geschrieben: %s\n", out.c_str());
    std::printf("  %d Takte, %.1f s, %.0f Hz, Spitzenpegel %.2f\n", bars, total, sr, peak);
    if (koerperVol > 0.0)
        std::printf("  realistische Klaenge: Snare-Koerper %.2f, Kick-Klick %.2f\n", koerperVol, klickVol);
    std::printf("  %zu Schläge, %zu Kicks, %zu Claps, %zu Hi-Hats, %zu Abschnitte, %zu Breaks/Drops\n", beats.size(),
                kicks.size(), claps.size(), hats.size(), sections.size(), changes.size());
    std::printf("  Zeitpunkte: %s\n", meta.c_str());
    return 0;
}
