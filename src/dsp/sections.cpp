#include "dsp/sections.h"

#include <algorithm>
#include <cmath>

namespace bb {

constexpr double Sections::kEdges[7];

Sections::Sections() { reset(); }

void Sections::reset() {
    raw_.clear();
    buf_.clear();
    t_ = -1e9;
    lastSection_ = -1e9;
    novelty_ = 0.0;
}

bool Sections::update(double nowMs, const std::vector<uint8_t>& spec, double binHz, int onsetsLast2s) {
    if (nowMs - t_ < 100.0) return false;
    t_ = nowMs;

    const int bins = static_cast<int>(spec.size());
    std::array<float, kFeat> f{};
    double tot = 0.0;
    for (int i = 0; i < bins; ++i) tot += spec[static_cast<size_t>(i)];
    f[0] = static_cast<float>(tot / bins / 255.0);
    for (int b = 0; b < 6; ++b) {
        const int a = std::max(1, static_cast<int>(std::floor(kEdges[b] / binHz)));
        const int z = std::min(bins - 1, static_cast<int>(std::ceil(kEdges[b + 1] / binHz)));
        double m = 0.0;
        for (int j = a; j <= z; ++j) m += spec[static_cast<size_t>(j)];
        f[static_cast<size_t>(1 + b)] = static_cast<float>(m / std::max(1, z - a + 1) / 255.0);
    }
    f[7] = static_cast<float>(std::min(1.0, onsetsLast2s / 10.0));

    // Über 1 s glätten, damit Schwankungen innerhalb eines Takts nicht zählen
    raw_.push_back(f);
    if (raw_.size() > 10) raw_.pop_front();
    std::array<float, kFeat> sm{};
    for (int i = 0; i < kFeat; ++i) {
        double s = 0.0;
        for (const auto& x : raw_) s += x[static_cast<size_t>(i)];
        sm[static_cast<size_t>(i)] = static_cast<float>(s / static_cast<double>(raw_.size()));
    }
    buf_.push_back(sm);
    if (buf_.size() > 100) buf_.pop_front();
    if (buf_.size() < 95) return false;

    const int N = static_cast<int>(buf_.size());
    const std::array<float, kFeat>& S = buf_.back();
    std::array<double, kFeat> L{}, Q{};
    // Vergleichsbasis: die 80 Messungen (8 s), die 1,5 s vor dem aktuellen Wert enden
    for (int k = N - 95; k < N - 15; ++k)
        for (int i = 0; i < kFeat; ++i) {
            const double v = buf_[static_cast<size_t>(k)][static_cast<size_t>(i)];
            L[static_cast<size_t>(i)] += v / 80.0;
            Q[static_cast<size_t>(i)] += v * v / 80.0;
        }
    double d = 0.0, mx = 0.0;
    for (int i = 0; i < kFeat; ++i) {
        const double sd = std::sqrt(std::max(0.0, Q[static_cast<size_t>(i)] - L[static_cast<size_t>(i)] * L[static_cast<size_t>(i)]));
        const double z = (S[static_cast<size_t>(i)] - L[static_cast<size_t>(i)]) / std::max(sd, 0.025);
        d += z * z;
        mx = std::max(mx, std::fabs(S[static_cast<size_t>(i)] - L[static_cast<size_t>(i)]));
        lastS_[static_cast<size_t>(i)] = S[static_cast<size_t>(i)];
        lastL_[static_cast<size_t>(i)] = L[static_cast<size_t>(i)];
        lastSd_[static_cast<size_t>(i)] = sd;
    }
    novelty_ = std::sqrt(d / kFeat);

    const double thr = 2.6 - sens_ * 1.6;
    if (novelty_ > thr && mx > 0.035 && nowMs - lastSection_ > 6000.0) {
        lastSection_ = nowMs;
        // Der neue Abschnitt wird zur neuen Vergleichsbasis
        while (buf_.size() > 15) buf_.pop_front();
        return true;
    }
    return false;
}

}  // namespace bb
