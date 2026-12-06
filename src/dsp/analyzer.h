// Gesamte Analysekette: Anschlagsfunktion, Takterkennung mit Taktgeber,
// Instrumententrennung, Abschnitts- und Tonarterkennung sowie das Byte-Spektrum
// für die Grafik. Dieselbe Klasse wird von BeatBridge.exe (Loopback) und vom
// Offline-Messprogramm benutzt.
#pragma once
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

#include "dsp/beat_tracker.h"
#include "dsp/chroma_core.h"
#include "dsp/instruments.h"
#include "dsp/key_detector.h"
#include "dsp/odf_core.h"
#include "dsp/sections.h"
#include "dsp/spectrum_analyser.h"

namespace bb {

// Zustand für Grafik, Server und Statusanzeige. Nur einfache Typen, damit er
// ohne Speicheranforderung in den Dreifachpuffer geschrieben werden kann.
struct AnalyzerState {
    double tMs = 0;            // Wanduhrzeit dieser Aktualisierung
    double bpm = 0;            // Tempo des Taktgebers
    double trackerBpm = 0;     // letzte Schätzung der Takterkennung
    double nextBeatInMs = 0;   // Zeit bis zum nächsten Schlag
    double oscNextMs = 0;      // Zeitpunkt des nächsten Schlags in der Wanduhr (für die MIDI-Clock)
    double periodMs = 500;     // Schlagabstand
    int64_t beatCount = 0;
    bool locked = false;
    bool active = false;
    double confidence = 0;
    double level = 0;          // Gesamtpegel 0..1
    double bassEnv = 0, midEnv = 0, highEnv = 0;
    double kickAge = 1e9, snareAge = 1e9, hatAge = 1e9;  // ms seit dem letzten Treffer
    double kickAmp = 0, snareAmp = 0, hatAmp = 0;
    double kickTau = 150, snareTau = 170, hatTau = 70;
    double sectionAge = 1e9;   // ms seit dem letzten Abschnittswechsel
    double novelty = 0;
    int keyIndex = -1;         // 0..11 Dur, 12..23 Moll
    double keyCorr = 0;
    double keyConf = 0;        // Sicherheit der angezeigten Tonart, 0..1
    double keyMargin = 0;      // Abstand zur zweitbesten Tonart
    double keyRootConf = 0;    // Sicherheit des Grundtons (Paralleltonarten zählen als gleich)
    double keyRootMargin = 0;  // Abstand zur besten Tonart mit anderem Grundton
    // Sekunden, die der Grundton ununterbrochen vorn liegt. Die Deluge-Ausgabe sendet
    // danach, nicht nach keyRootConf: Der Nutzer will den Ton frueh haben und nimmt eine
    // Korrektur in Kauf, die Anzeige soll aber ehrlich bleiben (siehe main.cpp).
    double keyRootHold = 0;
    int specBins = 0;          // belegte Einträge in freq
    uint8_t freq[1024] = {};   // Byte-Spektrum des 2048er-Analysers
    double binHz = 0;
};

// Lock-free Dreifachpuffer: der DSP-Thread schreibt ohne Sperre, Server- und
// Anzeige-Thread lesen immer einen vollständigen Zustand.
class StateBuffer {
public:
    void publish(const AnalyzerState& s);
    AnalyzerState read() const;

private:
    mutable AnalyzerState slots_[3];
    std::atomic<uint32_t> seq_{0};  // Bits 0..1 = Index, darüber der Zähler
};

class Analyzer {
public:
    explicit Analyzer(double sampleRate);

    void reset();

    // Mono-Samples einspeisen (beliebige Blockgröße).
    void process(const float* mono, int n);

    // Versatz zur Wanduhr: wallMs = audioMs + offset. Beim Loopback aus QPC bestimmt,
    // offline 0.
    void setWallOffsetMs(double ms) { wallOffset_ = ms; }
    double wallOffsetMs() const { return wallOffset_; }

    double audioMs() const { return totalSamples_ / sr_ * 1000.0; }
    double wallMs() const { return audioMs() + wallOffset_; }

    // Bedienelemente
    void setKickSensitivity(double v) { kickSens_ = v; }        // 0..100, Standard 22
    void setSectionSensitivity(double v) { sections_.setSensitivity(v / 100.0); }
    void setLeadMs(double ms) { tracker_.setLeadMs(ms); }
    // Wie die Deluge-Ausgabe Moll abbildet; bestimmt, was für die Grundton-Sicherheit
    // als gleichwertige Tonart gilt (siehe KeyDetector::rootConfidence)
    void setKeyRelativeMajor(bool on) { key_.setRelativeMajor(on); }
    // Tonarterkennung ganz abschalten. Sie ist der teuerste Teil der Analyse (FFT 8192
    // mit Schrittweite 4096, Spitzensuche, 24 Tonarten alle 500 ms). Wer nur den
    // Visualizer will und kein MIDI-Geraet bedient, spart sie sich.
    // Frequenzgewichtung der Anschlagsfunktion (zum Messen)
    void setBandWeights(double t, double m, double h) { odf_.setBandWeights(t, m, h); }
    // Staerke der Phasenregelung des Taktgebers (zum Messen)
    void setPhaseGain(double g) { tracker_.setPhaseGain(g); }
    void setKeyEnabled(bool on) { keyOn_ = on; }
    bool keyEnabled() const { return keyOn_; }
    // Gewicht der grossen Terz, wenn sie als 5. Oberton erklaerbar waere (siehe ChromaCore)
    void setFifthHarmonicWeight(double w) { chroma_.setFifthHarmonicWeight(w); }

    // Stimmung des Stücks (siehe ChromaCore): Schwelle setzen, Ergebnis abfragen
    void setTuningThreshold(double t) { chroma_.setTuningThreshold(t); }
    double tuningCents() const { return chroma_.tuningCents(); }
    double tuningConcentration() const { return chroma_.tuningConcentration(); }
    void setKeyThirdWeight(double w) { key_.setThirdWeight(w); }
    void setKeyBassWeight(double w) { key_.setBassWeight(w); }
    void setKeyRootWeight(double w) { key_.setRootWeight(w); }
    void setKeyCadenceWeight(double w) { key_.setCadenceWeight(w); }
    void setKeyDurationWeight(double w) { key_.setDurationWeight(w); }
    void setKeyProfile(int p) { key_.setProfile(p); }
    void setKeyChordTracking(bool on) { key_.setChordTracking(on); }
    void setKeyFifthWeight(double w) { key_.setFifthWeight(w); }

    BeatTracker& tracker() { return tracker_; }
    const Sections& sections() const { return sections_; }
    const KeyDetector& key() const { return key_; }
    Instruments& instruments() { return instr_; }

    // Aktueller Zustand (für Server/Anzeige)
    AnalyzerState snapshot() const;

    // --- Diagnose für den Offline-Test ---
    std::function<void(double)> onBeat;                     // Schlag des Taktgebers (ms)
    std::function<void(Instrument, double)> onInstrument;   // erkannter Anschlag
    std::function<void(double)> onSection;                  // Abschnittswechsel (ms)
    std::function<void(double, double)> onNovelty;          // Abstandsmaß (ms, Wert)
    std::function<void(double, int)> onKeyChange;           // Tonartwechsel (ms, Index)
    std::function<void(double, double, double)> onTempo;    // Tempo-Schätzung

    int64_t samples() const { return totalSamples_; }

private:
    void visualTick();
    void onOnset(double nowMs, double w);

    double sr_;
    double wallOffset_ = 0.0;
    bool keyOn_ = true;
    int64_t totalSamples_ = 0;

    OdfCore odf_;
    ChromaCore chroma_;
    SpectrumAnalyser anaV_;  // 2048, Glättung 0,55 – wie anaV der Seite
    SpectrumAnalyser anaB_;  // 1024, ohne Glättung – für den Kick-Spektralfluss
    BeatTracker tracker_;
    Instruments instr_;
    Sections sections_;
    KeyDetector key_;

    int hopVis_ = 800;  // Samples zwischen zwei Bildschritten (ca. 60 Hz)
    int visAcc_ = 0;

    // Zustand der einfachen Kick-Erkennung (aus analyse() der HTML-Version)
    std::vector<float> prevB_;
    std::deque<float> fluxHist_;
    double fluxMax_ = 0.0, lastOnset_ = -1e9, kickSens_ = 22.0;
    std::deque<double> onsets_;

    // Pegel-Hüllkurven
    double bMax_ = 0.1, mMax_ = 0.1, hMax_ = 0.1;
    double sB_ = 0, sM_ = 0, sH_ = 0, sL_ = 0;
    double acc_ = 0;

    int64_t beatCount_ = 0;
    double lastBeat_ = -1e9;

    AnalyzerState state_;
    StateBuffer pub_;
};

}  // namespace bb
