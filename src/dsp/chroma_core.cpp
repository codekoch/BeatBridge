#include "dsp/chroma_core.h"

#include <algorithm>
#include <cmath>

namespace bb {

ChromaCore::ChromaCore(double sampleRate)
    : fft_(kN),
      sr_(sampleRate),
      buf_(kN, 0.0f),
      win_(kN, 0.0f),
      mag_(kN / 2, 0.0f),
      pmag_(kN / 2, 0.0f),
      re_(kN, 0.0),
      im_(kN, 0.0) {
    for (int i = 0; i < kN; ++i)
        win_[static_cast<size_t>(i)] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * M_PI * i / kN));
    k0_ = static_cast<int>(std::ceil(40.0 / sampleRate * kN));
    k1_ = std::min(kN / 2 - 2, static_cast<int>(std::floor(2000.0 / sampleRate * kN)));
    peaks_.reserve(512);
}

void ChromaCore::reset() {
    std::fill(buf_.begin(), buf_.end(), 0.0f);
    std::fill(pmag_.begin(), pmag_.end(), 0.0f);
    pos_ = 0;
    fill_ = 0;
    total_ = 0;
    // Die Stimmung gehört zum Lied: Bei einem neuen Stück von vorn messen.
    tunX_ = tunY_ = tunOffset_ = tunKonz_ = 0.0;
}

void ChromaCore::feed(const float* mono, int n, const std::function<void(const ChromaFrame&)>& cb) {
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

        for (int k = k0_ - 1; k <= k1_ + 1; ++k)
            mag_[static_cast<size_t>(k)] =
                static_cast<float>(std::hypot(re_[static_cast<size_t>(k)], im_[static_cast<size_t>(k)]));

        ChromaFrame fr{};
        fr.endSample = total_;
        fr.chroma.fill(0.0f);
        fr.bass.fill(0.0f);

        peaks_.clear();
        for (int k = k0_; k <= k1_; ++k)
            if (mag_[static_cast<size_t>(k)] > mag_[static_cast<size_t>(k - 1)] &&
                mag_[static_cast<size_t>(k)] >= mag_[static_cast<size_t>(k + 1)])
                peaks_.push_back(k);

        double sumX = 0.0, sumY = 0.0, sumW = 0.0;  // zirkuläre Summe der Stimmabweichung
        // Für die Stimmung zählen nur kräftige Spitzen. Nimmt man jedes lokale Maximum,
        // überwiegen Rauschspitzen; ihre Abweichungen sind gleichverteilt und löschen die
        // Vektorsumme aus (gemessen: Einigkeit 0,07 bis 0,39, nie über der Schwelle).
        float maxMag = 0.0f;
        for (size_t pi = 0; pi < peaks_.size(); ++pi)
            maxMag = std::max(maxMag, mag_[static_cast<size_t>(peaks_[pi])]);
        const double tunMin = 0.05 * maxMag;
        for (size_t pi = 0; pi < peaks_.size(); ++pi) {
            const int k = peaks_[pi];
            double w = 1.0;
            // Obertonunterdrückung: Spitze als 2.-6. Oberton einer tieferen,
            // mindestens halb so starken Spitze erklärbar -> stark abschwächen
            for (int hn = 2; hn <= 6 && w == 1.0; ++hn) {
                const double gedaempft = (hn == 5) ? w5_ : 0.15;
                const double kb = static_cast<double>(k) / hn;
                if (kb < k0_ - 1) break;
                for (size_t qi = 0; qi < peaks_.size(); ++qi) {
                    const int q = peaks_[qi];
                    if (q >= k) break;
                    if (std::fabs(q - kb) <= 1.0 + kb * 0.012 &&
                        mag_[static_cast<size_t>(q)] >= 0.5f * mag_[static_cast<size_t>(k)]) {
                        w = gedaempft;
                        break;
                    }
                }
            }
            // Genaue Frequenz der Spitze (parabolische Interpolation): im Bass liegen
            // Halbtöne enger als die Bins
            const double a = std::log(mag_[static_cast<size_t>(k - 1)] + 1e-12);
            const double b = std::log(mag_[static_cast<size_t>(k)] + 1e-12);
            const double c = std::log(mag_[static_cast<size_t>(k + 1)] + 1e-12);
            const double den = a - 2.0 * b + c;
            const double dk = den < 0 ? 0.5 * (a - c) / den : 0.0;
            // Transienten-Unterdrückung: nur gehaltene Töne zählen voll
            const double st =
                std::max(std::max(pmag_[static_cast<size_t>(k - 1)], pmag_[static_cast<size_t>(k)]),
                         pmag_[static_cast<size_t>(k + 1)]) >= 0.5f * mag_[static_cast<size_t>(k)]
                    ? 1.0
                    : 0.15;
            const double hz = (k + dk) * sr_ / kN;
            if (hz <= 0) continue;
            const double v = w * st * std::sqrt(mag_[static_cast<size_t>(k)]);
            // Halbtonlage, noch ungerundet, gegen a' = 440 Hz
            const double m = 69.0 + 12.0 * std::log2(hz / 440.0);
            // Abweichung vom nächsten Halbton als Winkel sammeln (ein Umlauf = 1 Halbton)
            if (hz >= 55 && mag_[static_cast<size_t>(k)] >= tunMin) {
                const double abw = m - std::floor(m + 0.5);  // -0,5 … +0,5
                const double a2 = abw * 6.283185307179586;
                // linear gewichtet: ein kräftiger Ton soll die Stimmung bestimmen,
                // nicht der Chor der schwachen
                const double tw = mag_[static_cast<size_t>(k)] * w;
                sumX += tw * std::cos(a2);
                sumY += tw * std::sin(a2);
                sumW += tw;
            }
            // Zuordnen mit der bisher gemessenen Stimmung
            int pc = static_cast<int>(std::lround(m - tunOffset_)) % 12;
            pc = (pc + 12) % 12;
            if (hz >= 55) fr.chroma[static_cast<size_t>(pc)] += static_cast<float>(v);
            // Bass ab 55 Hz: darunter liegen vor allem Kick-Ausläufer; tiefere Basstöne
            // zählen über ihren 1. Oberton
            if (hz >= 55 && hz <= 260) fr.bass[static_cast<size_t>(pc)] += static_cast<float>(v);
        }

        // Stimmung fortschreiben: Vektorsumme über ca. 5 s mitteln, daraus Richtung
        // (= Abweichung in Halbtönen) und Länge (= Einigkeit der Spitzen).
        if (sumW > 1e-9) {
            constexpr double al = 0.02;  // ca. 5 s bei 93 ms je Frame
            tunX_ += (sumX / sumW - tunX_) * al;
            tunY_ += (sumY / sumW - tunY_) * al;
            tunKonz_ = std::sqrt(tunX_ * tunX_ + tunY_ * tunY_);
            tunOffset_ = tunKonz_ >= tunSchwelle_
                             ? std::atan2(tunY_, tunX_) / 6.283185307179586
                             : 0.0;
        }

        for (int k = k0_ - 1; k <= k1_ + 1; ++k) pmag_[static_cast<size_t>(k)] = mag_[static_cast<size_t>(k)];
        cb(fr);
    }
}

}  // namespace bb
