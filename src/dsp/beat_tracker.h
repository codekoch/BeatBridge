// Robuste Takterkennung nach dem Verfahren von BTrack (Adam Stark, QMUL),
// zusammen mit dem Taktgeber (PLL mit Schwungrad). Portiert aus der HTML-Version:
// btSample / btPredict / btTempo / btFeed, einschließlich aller gemessenen Parameter.
//
// Zeitbasis: alle Zeiten in Millisekunden der "Wanduhr" (beim Loopback: Audiozeit
// plus konstanter Versatz zur QPC-Uhr; offline: reine Audiozeit). Die Analyse
// liefert ihre Werte mit dem Zeitstempel des Frame-Endes; 8 ms Abzug ergibt die
// Frame-Mitte, wie in der Browser-Version.
#pragma once
#include <array>
#include <functional>
#include <vector>

namespace bb {

constexpr int kBpmMin = 70;
constexpr int kBpmMax = 180;
constexpr int kBpmCount = kBpmMax - kBpmMin + 1;  // 111 Stützstellen, 1 BPM Schritt

// Zahl der Schläge in Folge, nach denen eine große Phasenabweichung übernommen wird.
// Liegt die Abweichung auf einer Unterteilung des Schlags (Sechzehntel/Achtel), ist sie
// fast immer ein metrischer Versatz und braucht mehr Bestätigungen.
constexpr int kPhaseHold = 8;
constexpr int kPhaseHoldMetrical = 16;

class BeatTracker {
public:
    // sampleRate: Abtastrate; hopSamples: Schrittweite der Anschlagsfunktion (512)
    BeatTracker(double sampleRate, int hopSamples);

    void reset();

    // Ein Wert der Anschlagsfunktion. tMs = Zeit des Frame-Endes (Wanduhr, ms).
    void sample(double tMs, double x);

    // --- Zustand des Taktgebers ---
    bool locked() const { return locked_; }
    bool active() const { return active_; }
    double oscPeriodMs() const { return oscP_; }   // Schlagabstand
    double oscNextMs() const { return oscNext_; }  // Zeitpunkt des nächsten Schlags
    double trackerBpm() const { return bpm_; }     // letzte Tempo-Schätzung des Trackers
    double confidence() const { return conf_; }
    int warmSteps() const { return warm_; }

    // Nach dem Senden eines Schlags durch den Verbraucher: Phase weiterdrehen
    void advanceBeat() { oscNext_ += oscP_; }

    // Vorlauf in ms (Bedienelement der Seite); wird beim ersten Einrasten benutzt
    // Vorgewicht der Tempo-Schätzung: log-Gauß um ein bevorzugtes Tempo. Einstellbar,
    // damit sich die Wahl an echter Musik messen lässt (bb_offline --prior <bpm> <oktaven>).
    // Gewicht der halben Periode im Kammfilter (0 = aus, Audio2Midi verwendet 0,3).
    // Siehe die ausfuehrliche Begruendung in beat_tracker.cpp.
    void setHalfPeriodWeight(double w) { halbGew_ = w; }

    // Obere Grenze des Tempo-Suchbereichs in BPM (Standard 180, also mehr als eine
    // Oktave ueber kBpmMin = 70). Auf 140 gesetzt umfasst der Bereich genau eine
    // Oktave und Oktavfehler sind ausgeschlossen; siehe beat_tracker.cpp.
    void setMaxBpm(double b) { maxBpm_ = b; }

    void setTempoPrior(double centerBpm, double sigmaOct) {
        priorCenter_ = centerBpm;
        priorSigma_ = sigmaOct;
    }

    // Oktav-Korrektur gegen die systematische Bevorzugung des doppelten Tempos durch den
    // Kammfilter: Wird das halbe Tempo mindestens mit diesem Anteil so gut bewertet wie
    // das doppelte, bekommt es den Vorzug. 0 schaltet sie ab.
    void setOctaveFix(double anteil) { octFix_ = anteil; }

    void setLeadMs(double ms) { leadMs_ = ms; }

    // Diagnose: wird bei jeder neuen Tempo-Schätzung gerufen (tMs, bpm, conf)
    std::function<void(double, double, double)> onTempo;
    // Diagnose: wird bei jedem vorhergesagten Schlag gerufen (Zeit des Schlags in ms)
    std::function<void(double)> onPredict;
    // Diagnose der Phasenregelung: (Zeit, Fehler in ms, Zweig)
    // Staerke, mit der eine kleine Phasenabweichung ausgeregelt wird (Standard 0,35).
    // Zum Messen verstellbar: ein kleinerer Wert macht die Phase traeger und damit
    // ruhiger, reagiert aber langsamer auf echte Verschiebungen.
    void setPhaseGain(double g) { phaseGain_ = g; }
    // Zweig 0 = kleine Abweichung, mit 0,35 ausgeregelt
    //       1 = große Abweichung, noch abgewartet
    //       2 = große Abweichung, nach 8 Schlägen mit 0,5 übernommen
    std::function<void(double, double, int)> onPhase;

    // Phase von außen auf den nächsten Schlag setzen ("Downbeat"-Taste),
    // Tempo bleibt. Nur sinnvoll, solange eingerastet.
    void nudgePhase(double ms) { oscNext_ += ms; }

private:
    void weights();
    double scoreAt(const std::vector<float>& arr, int k) const;
    void predict(double tMs);
    void estimateTempo();
    void feed(double tbMs, double nowMs);
    void sampleOne(double tMs, double x);

    static constexpr int kN = 512;  // Länge der Puffer für ODF und kumulierten Score

    double sr_;
    int hop_;
    double hopSec_, hopMs_;
    double leadMs_ = 30.0;
    // Bevorzugtes Tempo des Vorgewichts: 110 BPM statt der 120 der Browser-Version.
    // An vier echten Liedern gemessen (docs/stufe1_messwerte.md, Abschnitt 8): Bei 120
    // rastete ein 88-BPM-Lied nur zu 56 % und ein 89-BPM-Lied nur zu 37 % auf dem
    // richtigen Tempo ein, bei 110 zu 100 % bzw. 68 %. Tiefer als 110 geht nicht:
    // Bei 105 verlor das 124-BPM-Testsignal sein Tempo.
    double priorCenter_ = 110.0, priorSigma_ = 0.75, octFix_ = 0.0;
    double halbGew_ = 0.3;     // Gewicht der halben Periode im Kammfilter
    double maxBpm_ = kBpmMax;  // obere Grenze des Suchbereichs

    std::vector<float> odf_, cs_;
    std::vector<float> w_;
    int wLo_ = 0, wHi_ = 0;
    double wTau_ = 0.0;

    double tau_ = 43.0;   // Schlagabstand in Schritten
    double bpm_ = 120.0;  // Tempo-Schätzung des Trackers
    int m0_ = 10, bc_ = -1;
    double lastT_ = 0.0;
    int warm_ = 0, good_ = 0, idle_ = 0;
    double recent_ = 0.0, peak_ = 1e-6, conf_ = 0.0;
    bool active_ = false;
    std::vector<double> est_;  // letzte 4 Tempo-Schätzungen
    std::vector<double> hist_;  // letzte 16 Schlagzeitpunkte (Feinabgleich)
    std::vector<double> delta_;  // Viterbi-Zustand über die 111 Tempi
    bool haveDelta_ = false;
    int tOut_ = 0, pOut_ = 0;
    double phaseGain_ = 0.35;
    double tCand_ = 0.0;
    std::vector<float> fut_;
    std::vector<float> acf_, xbuf_, obs_;
    std::array<std::array<float, kBpmCount>, kBpmCount> trans_{};

    // Taktgeber
    bool locked_ = false;
    double oscP_ = 500.0, oscNext_ = 0.0;
};

}  // namespace bb
