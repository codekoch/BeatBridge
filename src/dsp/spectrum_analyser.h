// Nachbildung des Web-Audio-AnalyserNode (Blackman-Fenster, zeitliche Glättung,
// Umrechnung in Bytes 0..255 zwischen minDb und maxDb).
//
// Warum nachgebildet und nicht neu gerechnet: Die Schwellen der Abschnittserkennung
// und der einfachen Kick-Erkennung sind in genau diesen Einheiten gemessen worden
// (Browser-Version 18). Eine andere Normierung würde alle Schwellen verschieben.
//
// Unterschied zum Browser: Dort wird der Analyser einmal pro Bild (ca. 60 Hz) gelesen,
// hier genau alle sampleRate/60 Samples. Das ist gleichmäßiger und von der Bildrate
// unabhängig, sonst identisch.
#pragma once
#include <cstdint>
#include <vector>

#include "dsp/fft.h"

namespace bb {

class SpectrumAnalyser {
public:
    SpectrumAnalyser(int fftSize, double sampleRate, double smoothing, double minDb = -90.0, double maxDb = -15.0);

    void push(const float* mono, int n);  // Ringpuffer füllen
    void update();                        // entspricht einem getByteFrequencyData-Aufruf
    void reset();

    int bins() const { return fftSize_ / 2; }
    double binHz() const { return sr_ / fftSize_; }
    const std::vector<uint8_t>& bytes() const { return bytes_; }   // getByteFrequencyData
    const std::vector<float>& linear() const { return smooth_; }   // geglätteter linearer Betrag

private:
    Fft fft_;
    int fftSize_;
    double sr_, smoothing_, minDb_, maxDb_;
    std::vector<float> ring_, win_, smooth_;
    std::vector<double> re_, im_;
    std::vector<uint8_t> bytes_;
    int pos_ = 0;
};

}  // namespace bb
