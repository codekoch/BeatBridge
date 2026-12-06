// Kick, Snare/Clap und Hi-Hat getrennt: je ein Frequenzband aus dem 1024er-Spektrum
// mit adaptiver Schwelle und Sperrzeit. Portiert aus bandSample der HTML-Version.
#pragma once
#include <array>
#include <functional>
#include <vector>

namespace bb {

enum class Instrument { Kick = 0, Snare = 1, Hat = 2 };

class Instruments {
public:
    Instruments();
    void reset();

    // tMs = Zeit des Frame-Endes (Wanduhr, ms); b0/b1/b2 = Energiezuwächse der Bänder,
    // body = Zuwachs im Snare-Körperband (150-400 Hz)
    void sample(double tMs, double b0, double b1, double b2, double body = 0.0);

    // Faktor, um den das Snare-Band das Hi-Hat-Band übersteigen muss (Standard 1,3
    // aus der HTML-Version, nie durchgerechnet - daher einstellbar zum Messen)
    void setSnareHatRatio(double r) { snareHat_ = r; }
    double snareHatRatio() const { return snareHat_; }

    // Obergrenze für den Körperzuwachs (150-400 Hz), bezogen auf den Snare-Zuwachs.
    //
    // Hintergrund: Eine Kick hat fast all ihre Energie unter 200 Hz. Im Snare-Band
    // 1,5-5 kHz erscheint davon trotzdem etwas - nicht als Klanginhalt, sondern als
    // Spektralleckage des Hann-Fensters, und die ist proportional zur Tieftonenergie.
    // Genau das war die Ursache der schwachen Snare-Genauigkeit: Von 24 Fehlmeldungen
    // am Testsignal lagen 23 auf einer Kick und keine einzige auf einer Hi-Hat.
    //
    // Der Standard 3,0 ist die Mitte des Plateaus 2,5-3,5, in dem drei Testsignale
    // (körperlose Snare, realistische mit Fellresonanz, sehr körperbetonte) zugleich
    // 100 % Erkennung und 94 % Genauigkeit erreichen. An echter Musik liegen die Werte
    // bei 0,3-0,9, dort greift das Kriterium also nicht - gemessen: identische Zahlen
    // mit und ohne. 0 = aus. Einzelheiten in docs/stufe1_messwerte.md, Abschnitt 18.
    void setSnareBodyMax(double r) { bodyMax_ = r; }
    double snareBodyMax() const { return bodyMax_; }

    // Hüllkurven zum Zeitpunkt nowMs (Kick/Snare/Hat, 0..1)
    std::array<double, 3> envelopes(double nowMs) const;
    double lastHitMs(Instrument i) const { return bands_[static_cast<size_t>(i)].last; }
    double lastAmp(Instrument i) const { return bands_[static_cast<size_t>(i)].a; }

    // Diagnose: Treffer melden (Instrument, Zeit in ms)
    std::function<void(Instrument, double)> onHit;
    // Diagnose für die Offline-Messung: alle Bandwerte je Frame (Zeit, Kick, Snare,
    // Hi-Hat, Körper). Im Betrieb nicht gesetzt und damit kostenlos.
    std::function<void(double, double, double, double, double)> onBands;

private:
    struct Band {
        std::vector<float> h;  // letzte 90 Werte für die adaptive Schwelle
        double last = -1e9;    // Zeit des letzten Treffers
        double a = 0.0;        // Anschlagsstärke
        double mx = 1e-6;      // langsam abklingendes Maximum
        double ref = 110.0;    // Sperrzeit in ms
        double tau = 150.0;    // Abklingzeit der Hüllkurve in ms
        double rel = 0.4;      // Mindestanteil am Maximum
    };
    std::array<Band, 3> bands_;
    double snareHat_ = 1.3;
    double bodyMax_ = 3.0;
};

}  // namespace bb
