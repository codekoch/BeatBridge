#include "dsp/spectrum_analyser.h"

#include <algorithm>
#include <cmath>

namespace bb {

SpectrumAnalyser::SpectrumAnalyser(int fftSize, double sampleRate, double smoothing, double minDb, double maxDb)
    : fft_(fftSize),
      fftSize_(fftSize),
      sr_(sampleRate),
      smoothing_(smoothing),
      minDb_(minDb),
      maxDb_(maxDb),
      ring_(static_cast<size_t>(fftSize), 0.0f),
      win_(static_cast<size_t>(fftSize), 0.0f),
      smooth_(static_cast<size_t>(fftSize / 2), 0.0f),
      re_(static_cast<size_t>(fftSize), 0.0),
      im_(static_cast<size_t>(fftSize), 0.0),
      bytes_(static_cast<size_t>(fftSize / 2), 0) {
    // Blackman-Fenster wie in der Web-Audio-Spezifikation
    for (int i = 0; i < fftSize; ++i) {
        const double a = 2.0 * M_PI * i / fftSize;
        win_[static_cast<size_t>(i)] = static_cast<float>(0.42 - 0.5 * std::cos(a) + 0.08 * std::cos(2.0 * a));
    }
}

void SpectrumAnalyser::reset() {
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    std::fill(smooth_.begin(), smooth_.end(), 0.0f);
    std::fill(bytes_.begin(), bytes_.end(), static_cast<uint8_t>(0));
    pos_ = 0;
}

void SpectrumAnalyser::push(const float* mono, int n) {
    for (int i = 0; i < n; ++i) {
        ring_[static_cast<size_t>(pos_)] = mono[i];
        pos_ = (pos_ + 1) % fftSize_;
    }
}

void SpectrumAnalyser::update() {
    for (int k = 0; k < fftSize_; ++k) {
        re_[static_cast<size_t>(k)] =
            ring_[static_cast<size_t>((pos_ + k) % fftSize_)] * win_[static_cast<size_t>(k)];
        im_[static_cast<size_t>(k)] = 0.0;
    }
    fft_.run(re_.data(), im_.data());

    const double scale = 1.0 / fftSize_;
    const double range = maxDb_ - minDb_;
    for (int k = 0; k < fftSize_ / 2; ++k) {
        const double mag = std::hypot(re_[static_cast<size_t>(k)], im_[static_cast<size_t>(k)]) * scale;
        const double sm = smoothing_ * smooth_[static_cast<size_t>(k)] + (1.0 - smoothing_) * mag;
        smooth_[static_cast<size_t>(k)] = static_cast<float>(sm);
        const double db = sm > 0 ? 20.0 * std::log10(sm) : -1000.0;
        const double v = 255.0 / range * (db - minDb_);
        bytes_[static_cast<size_t>(k)] = static_cast<uint8_t>(std::clamp(v, 0.0, 255.0));
    }
}

}  // namespace bb
