// Anschlagsfunktion (logarithmischer Spektralfluss bis 11 kHz) und Bandenergien
// für die Instrumententrennung. Portiert aus OdfCore der HTML-Version (Version 18).
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "dsp/fft.h"

namespace bb {

struct OdfFrame {
    int64_t endSample;  // Index des letzten im Fenster enthaltenen Samples (1-basierte Gesamtzahl)
    float odf;          // Anschlagsfunktion (gewichteter Spektralfluss)
    float bKick;        // linearer Energiezuwachs < 150 Hz
    float bSnare;       // linearer Energiezuwachs 1,5-5 kHz
    float bHat;         // linearer Energiezuwachs >= 6 kHz
    // Koerper der Snare: die Fellresonanz liegt hier, eine Hi-Hat hat dort fast
    // nichts. Dient der Unterscheidung beider im Band 1,5-5 kHz, in dem sich
    // Snare und Hi-Hat ueberlagern.
    float bBody;        // linearer Energiezuwachs 150-400 Hz
};

class OdfCore {
public:
    static constexpr int kN = 1024;   // Fensterlänge
    static constexpr int kHop = 512;  // Schrittweite

    explicit OdfCore(double sampleRate);

    // Mono-Samples einspeisen; der Rückruf kommt alle 512 Samples.
    void feed(const float* mono, int n, const std::function<void(const OdfFrame&)>& cb);

    void reset();

    /* Frequenzgewichtung der Anschlagsfunktion neu setzen (Standard 3,0 / 1,5 / 0,5 fuer
       < 250 Hz / < 2500 Hz / darueber).

       Warum das ein Stellhebel ist: Die Phase des Taktgebers wird gegen die
       Anschlagsfunktion geregelt, und die enthaelt jeden Transienten - Hi-Hats,
       Gitarrenanschlaege, Gesangseinsaetze. Wo die Kick aussetzt, folgt die Phase diesen
       und wandert vom Kick-Raster weg; gemessen bis 75 ms bei einem Lied, dessen Kick nur
       auf 40 % der Schlaege liegt. Eine staerkere Tieftongewichtung haelt die Phase
       naeher an der Kick - zu pruefen ist, was das mit der Tempoerkennung macht. */
    void setBandWeights(double tief, double mittel, double hoch);

private:
    Fft fft_;
    std::vector<float> buf_, win_;
    std::vector<double> re_, im_;
    std::vector<float> prev_, cur_, pl_, cl_;  // log-Betrag (prev/cur) und linearer Betrag (pl/cl)
    std::vector<float> wt_;                    // Frequenzgewichtung der Anschlagsfunktion
    std::vector<uint8_t> bd_;                  // Bandzuordnung für die Instrumente
    double sr_ = 0;                             // fuer setBandWeights
    int pos_ = 0, fill_ = 0, K_ = 0;
    int64_t total_ = 0;
};

}  // namespace bb
