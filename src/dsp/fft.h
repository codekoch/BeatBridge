// Radix-2-FFT, Aufbau wie in der HTML-Version (Bit-Umkehr + Butterflies),
// damit die Ergebnisse der portierten Analyse identisch sind.
#pragma once
#include <cstdint>
#include <vector>

namespace bb {

class Fft {
public:
    explicit Fft(int n);
    // Vorwaerts-FFT, in-place. Vorzeichen wie in JavaScript: e^(-2*pi*i*k*n/N)
    void run(double* re, double* im) const;
    int size() const { return n_; }

private:
    int n_;
    std::vector<uint32_t> rev_;
    std::vector<double> cos_, sin_;
};

}  // namespace bb
