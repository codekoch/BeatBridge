#include "dsp/odf_core.h"

#include <algorithm>
#include <cmath>

namespace bb {

OdfCore::OdfCore(double sampleRate)
    : fft_(kN),
      buf_(kN, 0.0f),
      win_(kN, 0.0f),
      re_(kN, 0.0),
      im_(kN, 0.0),
      prev_(kN / 2 + 1, 0.0f),
      cur_(kN / 2 + 1, 0.0f),
      pl_(kN / 2 + 1, 0.0f),
      cl_(kN / 2 + 1, 0.0f),
      wt_(kN / 2 + 1, 0.0f),
      bd_(kN / 2 + 1, 4) {
    sr_ = sampleRate;
    for (int i = 0; i < kN; ++i)
        win_[static_cast<size_t>(i)] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * M_PI * i / kN));
    // Nur bis 11 kHz auswerten: darüber liegt kaum rhythmische Information
    K_ = std::min(kN / 2, static_cast<int>(std::ceil(11000.0 / sampleRate * kN)));
    for (int k = 0; k <= kN / 2; ++k) {
        const double hz = k * sampleRate / kN;
        // Gewichtung: ohne sie rastet die Phase um eine Sechzehntel versetzt auf die Hi-Hats ein
        wt_[static_cast<size_t>(k)] = static_cast<float>(hz < 250 ? 3.0 : hz < 2500 ? 1.5 : 0.5);
        // 0 Kick, 1 Snare/Hi-Hat-Bereich, 2 Hi-Hat, 3 Snare-Koerper, 4 ungenutzt
        bd_[static_cast<size_t>(k)] = static_cast<uint8_t>(
            hz < 150 ? 0 : (hz >= 1500 && hz < 5000) ? 1 : hz >= 6000 ? 2
                                                      : (hz >= 150 && hz < 400) ? 3 : 4);
    }
}

void OdfCore::setBandWeights(double tief, double mittel, double hoch) {
    for (int k = 0; k <= kN / 2; ++k) {
        const double hz = k * sr_ / kN;
        wt_[static_cast<size_t>(k)] = static_cast<float>(hz < 250 ? tief : hz < 2500 ? mittel : hoch);
    }
}

void OdfCore::reset() {
    std::fill(buf_.begin(), buf_.end(), 0.0f);
    std::fill(prev_.begin(), prev_.end(), 0.0f);
    std::fill(cur_.begin(), cur_.end(), 0.0f);
    std::fill(pl_.begin(), pl_.end(), 0.0f);
    std::fill(cl_.begin(), cl_.end(), 0.0f);
    pos_ = 0;
    fill_ = 0;
    total_ = 0;
}

void OdfCore::feed(const float* mono, int n, const std::function<void(const OdfFrame&)>& cb) {
    for (int i = 0; i < n; ++i) {
        buf_[static_cast<size_t>(pos_)] = mono[i];
        pos_ = (pos_ + 1) % kN;
        ++total_;
        if (++fill_ < kHop) continue;
        fill_ = 0;

        for (int k = 0; k < kN; ++k) {
            re_[static_cast<size_t>(k)] =
                buf_[static_cast<size_t>((pos_ + k) % kN)] * win_[static_cast<size_t>(k)];
            im_[static_cast<size_t>(k)] = 0.0;
        }
        fft_.run(re_.data(), im_.data());

        double f = 0.0, b0 = 0.0, b1 = 0.0, b2 = 0.0, b3 = 0.0;
        for (int k = 1; k < K_; ++k) {
            const double lin = std::hypot(re_[static_cast<size_t>(k)], im_[static_cast<size_t>(k)]);
            const double m = std::log(1.0 + 100.0 * lin);
            cur_[static_cast<size_t>(k)] = static_cast<float>(m);
            cl_[static_cast<size_t>(k)] = static_cast<float>(lin);
            // SuperFlux-artig: Zuwachs gegenüber dem Maximum der drei Nachbar-Bins des vorigen Frames
            const double d = m - std::max(std::max(prev_[static_cast<size_t>(k - 1)], prev_[static_cast<size_t>(k)]),
                                          prev_[static_cast<size_t>(k + 1)]);
            if (d > 0) f += d * wt_[static_cast<size_t>(k)];
            // Instrumente: Zuwachs der tatsächlichen (linearen) Energie je Band
            const double dl = lin - pl_[static_cast<size_t>(k)];
            if (dl > 0) {
                switch (bd_[static_cast<size_t>(k)]) {
                    case 0: b0 += dl; break;
                    case 1: b1 += dl; break;
                    case 2: b2 += dl; break;
                    case 3: b3 += dl; break;
                    default: break;
                }
            }
        }
        prev_.swap(cur_);
        pl_.swap(cl_);

        const OdfFrame fr{total_, static_cast<float>(f), static_cast<float>(b0), static_cast<float>(b1),
                          static_cast<float>(b2), static_cast<float>(b3)};
        cb(fr);
    }
}

}  // namespace bb
