// Tonarterkennung: Profile nach David Temperley plus Anteil des Grundtons im Bass,
// Wechsel erst nach 8 Bestätigungen (ca. 4 s). Portiert aus keySample der HTML-Version.
//
// Mittelung zweistufig, übernommen aus dem Vorgängerprojekt Audio2Midi
// (realtime_bpm_key_midiclock.py, KEY_EMA_SEC):
//   50 % schnelle EMA über ca. 15 s  -> reagiert zügig auf gefestigte neue Evidenz
//   50 % Gesamtmittel seit Liedbeginn -> einzelne Akkordwechsel kippen sie nicht,
//                                        und die Erkennung wird mit der Laufzeit sicherer
// Nach mehr als 2 s Stille gilt das Lied als beendet: beide Stufen werden zurückgesetzt.
#pragma once
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace bb {

class KeyDetector {
public:
    void reset();

    // tMs: Zeit (ms); chroma/bass: Verteilungen eines Chroma-Frames.
    // Rückgabe: true, wenn sich die erkannte Tonart geändert hat.
    bool sample(double tMs, const std::array<float, 12>& chroma, const std::array<float, 12>& bass);

    int key() const { return cur_; }        // 0..11 Dur, 12..23 Moll, -1 unbekannt
    int keyWithoutBass() const { return raw_; }
    double correlation() const { return corr_; }
    double currentCorrelation() const { return curCorr_; }  // Korrelation der angezeigten Tonart
    double bassShare() const { return rel_; }
    int samples() const { return n_; }

    // Sicherheit der angezeigten Tonart, 0..1:
    //
    //   max( Übereinstimmung × Abstand , Führungsdauer / 20 s ) × Reife
    //
    //   Übereinstimmung = (Korrelation − 0,4) / 0,3   passt die Tonhäufigkeit zum Profil?
    //   Abstand         = Abstand zur zweitbesten / 0,15
    //   Führungsdauer   = Sekunden ununterbrochen vorn / 20 (kHoldSec)
    //   Reife           = Zahl der Schritte / 160 (ca. 15 s)
    //
    // Jedes auf 0..1 begrenzt. Beginnt ein neues Lied, setzt die Mittelung zurück und
    // die Reife zieht die Sicherheit sofort nach unten.
    //
    // Die zwei Wege sind nötig, weil die Korrelation etwas anderes misst, als sie zu
    // messen scheint: wie prototypisch ein Lied gebaut ist, nicht wie sicher seine
    // Tonart erkannt wurde. Ein modales Stück (Assez, E-mixolydisch) kommt nie über
    // 0,58, obwohl sein Grundton feststeht. Gemessen an zehn Liedern, siehe
    // docs/stufe1_messwerte.md, Abschnitt 11.
    double confidence() const { return conf_; }
    double margin() const { return margin_; }   // Abstand der angezeigten zur zweitbesten Tonart

    // Sicherheit des *Grundtons*, 0..1 – dieselbe Formel, aber der Abstand zählt nur
    // gegen Tonarten, die einen ANDEREN Grundton ergeben würden.
    //
    // Grund: Paralleltonarten haben denselben Tonvorrat (e-Moll / G-Dur, g-Moll / B-Dur),
    // ihre Bewertungen liegen deshalb dicht beieinander und die Tonart-Sicherheit bleibt
    // klein – zu Recht, denn welche von beiden es ist, lässt sich am Tonvorrat nicht
    // entscheiden. Für die Deluge-Ausgabe ist das aber einerlei: Mit „Moll als paralleles
    // Dur“ senden e-Moll und G-Dur beide ein G. Die Ausgabe darf sich also an diesem
    // Wert ausrichten statt an der Tonart-Sicherheit.
    double rootConfidence() const { return rootConf_; }
    double rootMargin() const { return rootMargin_; }

    // Wie lange (Sekunden) der Grundton der angezeigten Tonart ununterbrochen vorn
    // liegt. Mass fuer die Eindeutigkeit der Entscheidung ueber die Zeit - anders als
    // die Korrelation, die nur sagt, wie prototypisch das Lied gebaut ist.
    double rootHold() const { return rootHold_; }

    // Bildet Moll auf das parallele Dur ab (wie die Deluge-Ausgabe, [deluge] mollalsdur).
    // Bestimmt, welche Tonarten für rootConfidence() als gleichwertig gelten.
    void setRelativeMajor(bool on) { relMajor_ = on; }

    // Zusatzgewicht für die Terz über dem Grundton (0 = aus).
    //
    // Die Korrelation mittelt über alle zwölf Töne und behandelt die Terz wie jeden
    // anderen. Musikalisch ist sie aber der einzige Ton, der Dur von Moll trennt, während
    // die Septime frei variiert wird (mixolydisch, dorisch). Gemessen an „Assez": großes
    // Terzverhältnis spricht für Dur, obwohl der Tonvorrat in Summe nach Moll aussieht.
    void setThirdWeight(double w) { terzW_ = w; }

    // Gewicht des Grundton-Anteils im Bass (Standard 1,5).
    //
    // Anlass: ‚You Ain’t Seen Nothing Yet‘ (A-Dur) wurde als D-Dur erkannt. Beide
    // Tonarten haben fast denselben Tonvorrat – der Unterschied ist gis gegen g, und
    // beide Toene kommen gleich oft vor. Entschieden wird dann allein ueber die
    // Haeufigkeit des Grundtons, und das Lied spielt seine Subdominante oefter als
    // seine Tonika. Der Bass traegt den Grundton zuverlaessiger als die
    // Gesamthaeufigkeit, deshalb ist sein Gewicht der richtige Stellhebel.
    void setBassWeight(double w) { bassW_ = w; }

    // Gewicht von Grundton und Quinte IM PROFIL (je 1,0 = unveraendert).
    //
    // Fast alle Fehlerkennungen an den Testliedern sind Quintfehler: Es gewinnt die
    // Dominante oder Subdominante statt der Tonika. Im Temperley-Profil ist die Quinte
    // mit 4,5 fast so stark wie der Grundton mit 5,0 - ein Stueck mit viel Quinte passt
    // deshalb auch gut zum Profil seiner Dominante. Diese beiden Stellschrauben machen
    // das messbar.
    void setRootWeight(double w) { grundGew_ = w; }

    // Gewicht des Kadenz-Kriteriums (0 = aus).
    //
    // Die Tonhäufigkeit allein kann Tonika und Dominante nicht trennen: Ein Stück in
    // A-Dur, das viel D spielt, sieht nach D-Dur aus (gemessen an „You Ain't Seen
    // Nothing Yet"). Welcher Ton die Tonika ist, zeigt aber die AKKORDFOLGE – vor allem
    // der Schritt von der Dominante zur Tonika (V → I) und der Schlussakkord. Diese
    // Information steckt in der Häufigkeit gar nicht, deshalb ist sie der einzige Weg
    // aus dem Quintfehler.
    void setCadenceWeight(double w) { kadW_ = w; }

    // Gewicht des Akkorddauer-Kriteriums (0 = aus).
    //
    // Gezaehlt wird, wie lange ein Akkord auf dem Grundton einer Tonart steht. Die
    // Tonika wird laenger gehalten als die Subdominante; das trennt die beiden, wo die
    // Tonhaeufigkeit und auch die Akkordfolge versagen (A -> D ist in A-Dur ein Gang zur
    // Subdominante, in D-Dur ein Schluss - dieselbe Bewegung).
    void setDurationWeight(double w) { dauerW_ = w; }

    // Fuer die Fehlersuche: Anteil der Zeit je Akkord-Grundton
    const std::array<double, 12>& chordDurations() const { return dauer_; }
    double chordDurationTotal() const { return dauerN_; }

    // Welches Tonartprofil: 0 = Temperley (Standard), 1 = aus ifeelvoid/keyfinder.
    // Zur Herkunft und zur Lizenz des zweiten Profils siehe key_detector.cpp.
    void setProfile(int p) { profil_ = p; }

    // Akkordverfolgung auch ohne Kadenz-Gewicht mitlaufen lassen (fuer die Diagnose).
    void setChordTracking(bool on) { chordTrack_ = on; }

    // Für die Fehlersuche: die erkannte Akkordfolge (Zeit in s, Akkord 0..23)
    const std::vector<std::pair<double, int>>& chords() const { return chordLog_; }
    static std::string chordName(int c);
    void setFifthWeight(double w) { quintGew_ = w; }

    // Für die Fehlersuche: das Entscheidungsprofil (12 Tonhäufigkeiten, normiert) und
    // die Bewertungen aller 24 Tonarten aus dem letzten Schritt. Daran ist abzulesen,
    // ob ein Ton fehlt – etwa die große Terz, wenn sie als Oberton gedämpft wurde.
    const std::array<double, 12>& profile() const { return prof_; }
    const std::array<double, 24>& scores() const { return score_; }

    static std::string name(int k);  // deutsche Schreibweise, Dur groß, Moll klein
    static std::string rootName(int pc);

private:
    static double pearson(const std::array<double, 12>& x, const double* p, int r);

    std::array<double, 12> ch_{};       // schnelle EMA
    std::array<double, 12> bass_{};
    std::array<double, 12> cumCh_{};    // Summen seit Liedbeginn
    std::array<double, 12> cumBass_{};
    double cumN_ = 0, cumNb_ = 0;
    int quiet_ = 0, n_ = 0, cur_ = -1, cand_ = -1, candN_ = 0, raw_ = -1;
    int langCand_ = -1, langN_ = 0;  // Tonart, die hartnäckig knapp vorn liegt
    double corr_ = 0.0, rel_ = 0.0, t_ = -1e9, conf_ = 0.0, margin_ = 0.0;
    double rootConf_ = 0.0, rootMargin_ = 0.0, curCorr_ = 0.0;
    double rootHold_ = 0.0, hold_ = 0.0, dtSec_ = 0.5;  // Fuehrungsdauern, Schrittweite
    std::array<double, 12> prof_{};
    std::array<double, 24> score_{};
    double terzW_ = 0.3;  // an sechs Liedern gemessen, siehe docs/stufe1_messwerte.md
    double bassW_ = 1.5;  // Gewicht des Grundtons im Bass
    double grundGew_ = 1.0, quintGew_ = 1.0;  // Profilgewichte
    double kadW_ = 0.0;                       // Gewicht des Kadenz-Kriteriums
    bool chordTrack_ = false;                 // Akkorde auch ohne Kadenz mitschreiben
    int profil_ = 1;                          // 0 = Temperley, 1 = keyfinder/EDM (gemessen besser)

    // --- Akkordverfolgung (für das Kadenz-Kriterium) ---
    int bestChord(const std::array<double, 12>& v) const;
    double kadenz(int k) const;
    std::array<double, 12> chWin_{};          // gleitendes Mittel für die Akkordschätzung
    std::array<float, 576> trans_{};          // Übergänge 24x24, über das Lied kumuliert
    std::vector<std::pair<double, int>> chordLog_;
    int chordCand_ = -1, chordHold_ = 0;      // Kandidat und wie lange er schon führt
    int chordCur_ = -1;                       // zuletzt bestätigter Akkord
    double transN_ = 0.0;                     // Zahl der gezählten Übergänge
    std::array<double, 12> dauer_{};          // Haltedauer je Akkord-Grundton (s)
    double dauerN_ = 0.0, chordSeit_ = 0.0;
    double dauerW_ = 0.6;                     // Gewicht des Dauer-Kriteriums (gemessen)
    double akkordDauer(int k) const;
    bool relMajor_ = true;
};

}  // namespace bb
