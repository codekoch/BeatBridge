#include "dsp/fft.h"

#include <cmath>

namespace bb {

Fft::Fft(int n) : n_(n), rev_(static_cast<size_t>(n)), cos_(static_cast<size_t>(n / 2)), sin_(static_cast<size_t>(n / 2)) {
    int bits = 0;
    while ((1 << bits) < n) ++bits;
    for (int i = 0; i < n; ++i) {
        uint32_t r = 0, x = static_cast<uint32_t>(i);
        for (int b = 0; b < bits; ++b) { r = (r << 1) | (x & 1u); x >>= 1; }
        rev_[static_cast<size_t>(i)] = r;
    }
    for (int i = 0; i < n / 2; ++i) {
        cos_[static_cast<size_t>(i)] = std::cos(-2.0 * M_PI * i / n);
        sin_[static_cast<size_t>(i)] = std::sin(-2.0 * M_PI * i / n);
    }
}

void Fft::run(double* re, double* im) const {
    const int N = n_;
    for (int i = 0; i < N; ++i) {
        const int j = static_cast<int>(rev_[static_cast<size_t>(i)]);
        if (j > i) {
            double t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (int size = 2; size <= N; size <<= 1) {
        const int half = size >> 1, step = N / size;
        for (int i = 0; i < N; i += size) {
            for (int j = 0, k = 0; j < half; ++j, k += step) {
                const int a = i + j, b = a + half;
                const double c = cos_[static_cast<size_t>(k)], s = sin_[static_cast<size_t>(k)];
                const double tr = re[b] * c - im[b] * s;
                const double ti = re[b] * s + im[b] * c;
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr;        im[a] += ti;
            }
        }
    }
}

}  // namespace bb
