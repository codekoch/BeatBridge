#include "dsp/instruments.h"

#include <algorithm>
#include <cmath>

namespace bb {

Instruments::Instruments() {
    bands_[0].ref = 110.0; bands_[0].tau = 150.0; bands_[0].rel = 0.40;  // Kick
    bands_[1].ref = 90.0;  bands_[1].tau = 170.0; bands_[1].rel = 0.35;  // Snare/Clap
    bands_[2].ref = 55.0;  bands_[2].tau = 70.0;  bands_[2].rel = 0.15;  // Hi-Hat
    for (auto& b : bands_) b.h.reserve(90);
}

void Instruments::reset() {
    for (auto& b : bands_) {
        b.h.clear();
        b.last = -1e9;
        b.a = 0.0;
        b.mx = 1e-6;
    }
}

void Instruments::sample(double tMs, double b0, double b1, double b2, double body) {
    const double v[3] = {b0, b1, b2};
    const double pt = tMs - 8.0;  // Frame-Mitte
    if (onBands) onBands(pt, b0, b1, b2, body);
    for (int b = 0; b < 3; ++b) {
        Band& B = bands_[static_cast<size_t>(b)];
        const double x = v[b];
        if (B.h.size() >= 20) {
            double m = 0.0, q = 0.0;
            for (float y : B.h) {
                m += y;
                q += static_cast<double>(y) * y;
            }
            m /= static_cast<double>(B.h.size());
            const double sd = std::sqrt(std::max(0.0, q / static_cast<double>(B.h.size()) - m * m));
            // Snare/Clap nur, wenn ihr Band deutlich stärker anspringt als das Hi-Hat-Band
            // Die Snare hat zwei zusätzliche Bedingungen: Ihr Band muss das Hi-Hat-Band
            // übersteigen, und der Körperzuwachs darf es nicht beherrschen (sonst ist
            // es die Leckage einer Kick - siehe setSnareBodyMax).
            const bool snareOk = x > snareHat_ * v[2] && (bodyMax_ <= 0.0 || body < bodyMax_ * x);
            if (x > m + 2.0 * sd && x > B.mx * B.rel && pt - B.last > B.ref && (b != 1 || snareOk)) {
                B.last = pt;
                B.a = 0.55 + 0.45 * std::min(1.0, (x - m) / (4.0 * sd + 1e-9));
                if (onHit) onHit(static_cast<Instrument>(b), pt);
            }
        }
        B.mx = std::max(x, B.mx * 0.9995);
        B.h.push_back(static_cast<float>(x));
        if (B.h.size() > 90) B.h.erase(B.h.begin());
    }
}

std::array<double, 3> Instruments::envelopes(double nowMs) const {
    std::array<double, 3> e{};
    for (int b = 0; b < 3; ++b) {
        const Band& B = bands_[static_cast<size_t>(b)];
        const double d = nowMs - B.last;
        e[static_cast<size_t>(b)] = d < 0 ? 0.0 : B.a * std::exp(-d / B.tau);
    }
    return e;
}

}  // namespace bb
