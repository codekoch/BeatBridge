// Tonhöhenverteilung (Chromagramm) für die Tonarterkennung:
// 8192er-FFT alle 4096 Samples, Spektralspitzen mit Obertonunterdrückung und
// Transienten-Unterdrückung. Portiert aus ChromaCore der HTML-Version.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "dsp/fft.h"

namespace bb {

struct ChromaFrame {
    int64_t endSample;
    std::array<float, 12> chroma;  // Töne 55-2000 Hz
    std::array<float, 12> bass;    // Bass 55-260 Hz
};

class ChromaCore {
public:
    static constexpr int kN = 8192;
    static constexpr int kHop = 4096;

    explicit ChromaCore(double sampleRate);
    void feed(const float* mono, int n, const std::function<void(const ChromaFrame&)>& cb);
    void reset();

    // Gewicht für eine Spitze, die als 5. Oberton eines tieferen Tons erklärbar wäre.
    //
    // Der 5. Oberton ist zwei Oktaven plus eine GROSSE TERZ über dem Grundton – also
    // genau der Ton, der Dur von Moll unterscheidet. Wird er wie die übrigen Obertöne
    // auf 0,15 gedämpft, verliert ein Dur-Stück über einem kräftigen Grundton-Bass sein
    // Unterscheidungsmerkmal und kann als Moll erkannt werden. Die anderen Faktoren
    // (2, 4 = Oktave; 3, 6 = Quinte) treffen keinen tonartrelevanten Ton.
    void setFifthHarmonicWeight(double w) { w5_ = w; }

    // Stimmung des Stücks mitführen und die Halbton-Zuordnung danach ausrichten.
    //
    // Bisher wurde fest gegen a' = 440 Hz zugeordnet. Liegt eine Aufnahme daneben – ältere
    // Einspielungen, Plattenrips, alles was im Tempo verschoben wurde –, fallen die
    // Spitzen zwischen zwei Halbtöne und verteilen sich auf beide. Betroffen ist genau
    // der Unterschied zwischen benachbarten Tonarten (D-Dur gegen a-Moll: cis gegen c).
    //
    // Verfahren (zirkuläre Statistik): Die Abweichung jeder Spitze vom nächsten Halbton
    // wird als Winkel auf einem Kreis aufgefasst (ein voller Umlauf = ein Halbton) und
    // mit ihrer Stärke gewichtet aufsummiert. Die Länge der Vektorsumme ist ein Maß
    // dafür, wie einig sich die Spitzen sind; nur wenn sie über der Schwelle liegt, wird
    // korrigiert. Perkussives Material ergibt eine kurze Summe und bleibt wirkungslos.
    //
    // Angewandt wird der über die Zeit gemittelte Wert, also mit einem Frame Verzögerung:
    // Die Stimmung ändert sich innerhalb eines Liedes nicht, eine Schätzung aus einem
    // einzelnen Frame wäre dagegen verrauscht.
    void setTuningThreshold(double t) { tunSchwelle_ = t; }  // > 1 schaltet die Korrektur ab
    double tuningOffset() const { return tunOffset_; }       // Halbtöne, -0,5 … +0,5
    double tuningCents() const { return tunOffset_ * 100.0; }
    double tuningConcentration() const { return tunKonz_; }  // 0 … 1

private:
    Fft fft_;
    double sr_;
    std::vector<float> buf_, win_, mag_, pmag_;
    std::vector<double> re_, im_;
    std::vector<int> peaks_;
    double w5_ = 0.15;
    double tunX_ = 0.0, tunY_ = 0.0;   // gemittelte Vektorsumme der Abweichungen
    double tunOffset_ = 0.0, tunKonz_ = 0.0;
    double tunSchwelle_ = 0.5;
    int pos_ = 0, fill_ = 0, k0_ = 0, k1_ = 0;
    int64_t total_ = 0;
};

}  // namespace bb
