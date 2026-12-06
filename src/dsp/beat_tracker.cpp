#include "dsp/beat_tracker.h"

#include <algorithm>
#include <cmath>

namespace bb {

BeatTracker::BeatTracker(double sampleRate, int hopSamples)
    : sr_(sampleRate),
      hop_(hopSamples),
      hopSec_(hopSamples / sampleRate),
      hopMs_(hopSamples / sampleRate * 1000.0),
      odf_(kN, 0.0f),
      cs_(kN, 0.0f) {
    // Übergangsmatrix der Viterbi-Glättung: benachbarte Tempi sind wahrscheinlich,
    // der kleine Sockel 0,0005 erlaubt echte Tempowechsel.
    //
    // Hier stand zeitweise eine Strafe für Sprünge auf 4/3, 3/4, 3/2 und 2/3 des
    // bisherigen Tempos, gegen den Hemiolen-Fehler bei der Egmont-Ouvertüre. Sie war
    // **wirkungslos**, und zwar aus einem grundsätzlichen Grund: Der Viterbi-Schritt
    // nimmt das Maximum über alle Vorgänger, der Pfad kann also schrittweise über die
    // Nachbarn wandern (160 → 150 → 140 → …). Eine Strafe auf den direkten Sprung
    // kostet dann nichts. Gemessen: vier Gewichte von 1,0 bis 0,03, überall dasselbe
    // Ergebnis. Gelöst wurde das Problem stattdessen im Kammfilter (halbe Periode).
    for (int i = 0; i < kBpmCount; ++i)
        for (int j = 0; j < kBpmCount; ++j)
            trans_[static_cast<size_t>(i)][static_cast<size_t>(j)] =
                static_cast<float>(std::exp(-0.5 * std::pow((i - j) / 2.5, 2.0)) + 0.0005);
    obs_.resize(kBpmCount);
    xbuf_.resize(kN);
    reset();
}

void BeatTracker::reset() {
    std::fill(odf_.begin(), odf_.end(), 0.0f);
    std::fill(cs_.begin(), cs_.end(), 0.0f);
    est_.clear();
    hist_.clear();
    delta_.assign(kBpmCount, 0.0);
    haveDelta_ = false;
    warm_ = 0;
    good_ = 0;
    idle_ = 0;
    recent_ = 0.0;
    peak_ = 1e-6;
    conf_ = 0.0;
    active_ = false;
    m0_ = 10;
    bc_ = -1;
    lastT_ = 0.0;
    tOut_ = 0;
    pOut_ = 0;
    tCand_ = 0.0;
    wTau_ = 0.0;
    locked_ = false;
    bpm_ = 120.0;
    tau_ = 60.0 / (120.0 * hopSec_);
    oscP_ = 60000.0 / 120.0;
    oscNext_ = 0.0;
}

void BeatTracker::weights() {
    const double t = tau_;
    const int lo = static_cast<int>(std::lround(t / 2.0));
    const int hi = static_cast<int>(std::lround(2.0 * t));
    w_.assign(static_cast<size_t>(hi + 1), 0.0f);
    // Log-Gauß um den Schlagabstand: der Score wird dort gesucht, wo ein Schlag erwartet wird
    for (int d = lo; d <= hi; ++d)
        w_[static_cast<size_t>(d)] = static_cast<float>(std::exp(-0.5 * std::pow(5.0 * std::log(d / t), 2.0)));
    wLo_ = lo;
    wHi_ = hi;
    wTau_ = t;
}

double BeatTracker::scoreAt(const std::vector<float>& arr, int k) const {
    double mx = 0.0;
    for (int d = wLo_; d <= wHi_; ++d) {
        const int j = k - d;
        if (j < 0) break;
        if (j >= static_cast<int>(arr.size())) continue;
        const double s = static_cast<double>(w_[static_cast<size_t>(d)]) * arr[static_cast<size_t>(j)];
        if (s > mx) mx = s;
    }
    return mx;
}

void BeatTracker::sample(double tMs, double x) {
    if (lastT_ != 0.0) {
        const int gap = static_cast<int>(std::lround((tMs - lastT_) / hopMs_)) - 1;
        if (gap > 0 && gap < 200) {
            // Lücke (z. B. Stille im Loopback): mit Nullwerten auffüllen, damit die
            // Zeitachse stimmt. Die Browser-Version füllte nur die letzten zwei
            // Schritte auf; hier wird die ganze Lücke gefüllt.
            for (int g = gap; g > 0; --g) {
                lastT_ = tMs - g * hopMs_;
                sampleOne(lastT_, 0.0);
            }
        } else if (gap < -2) {
            return;  // Wert aus der Vergangenheit: verwerfen
        }
    }
    lastT_ = tMs;
    sampleOne(tMs, x);
}

void BeatTracker::sampleOne(double tMs, double x) {
    if (wTau_ != tau_) weights();

    // Aktivität: gleitender Mittelwert gegen ein langsam abklingendes Maximum
    recent_ += (x - recent_) * 0.008;
    peak_ = std::max(recent_, peak_ * 0.9997);
    active_ = recent_ > 0.12 * peak_ && recent_ > 1e-3;
    if (active_) ++warm_;

    const double sc = scoreAt(cs_, kN);

    std::move(odf_.begin() + 1, odf_.end(), odf_.begin());
    odf_[kN - 1] = static_cast<float>(x);
    std::move(cs_.begin() + 1, cs_.end(), cs_.begin());
    cs_[kN - 1] = static_cast<float>(0.1 * x + 0.9 * sc);

    --m0_;
    --bc_;
    if (m0_ <= 0) predict(tMs);
    if (bc_ == 0) estimateTempo();
}

void BeatTracker::predict(double tMs) {
    const int L = std::max(8, static_cast<int>(std::lround(tau_)));
    fut_.assign(static_cast<size_t>(kN + L), 0.0f);
    std::copy(cs_.begin(), cs_.end(), fut_.begin());
    // Score ohne neue Anschläge fortsetzen
    for (int k = kN; k < kN + L; ++k) fut_[static_cast<size_t>(k)] = static_cast<float>(0.9 * scoreAt(fut_, k));

    double best = -1.0;
    int bi = 0;
    for (int k = 0; k < L; ++k) {
        // Gauß um einen halben Schlag in die Zukunft (sigma = L/2)
        const double g = std::exp(-std::pow(k - L / 2.0, 2.0) / (2.0 * std::pow(L / 2.0, 2.0)));
        const double s = fut_[static_cast<size_t>(kN + k)] * g;
        if (s > best) {
            best = s;
            bi = k;
        }
    }
    bc_ = bi + 1;
    m0_ = bc_ + static_cast<int>(std::lround(L / 2.0));
    feed(tMs + bc_ * hopMs_, tMs);
}

void BeatTracker::estimateTempo() {
    // Adaptive Schwelle: gleitender Mittelwert +-7 abziehen
    for (int i = 0; i < kN; ++i) {
        double s = 0.0;
        int c = 0;
        for (int j = std::max(0, i - 7); j <= std::min(kN - 1, i + 7); ++j) {
            s += odf_[static_cast<size_t>(j)];
            ++c;
        }
        xbuf_[static_cast<size_t>(i)] = static_cast<float>(std::max(0.0, odf_[static_cast<size_t>(i)] - s / c));
    }

    const int maxLag = std::min(kN - 2, static_cast<int>(std::ceil(4.0 * 60.0 / (70.0 * hopSec_))) + 4);
    acf_.assign(static_cast<size_t>(maxLag + 1), 0.0f);
    for (int l = 1; l <= maxLag; ++l) {
        double s = 0.0;
        for (int n = 0; n + l < kN; ++n) s += xbuf_[static_cast<size_t>(n)] * xbuf_[static_cast<size_t>(n + l)];
        acf_[static_cast<size_t>(l)] = static_cast<float>(s / (kN - l));  // normiert durch N-l
    }

    double mn = 1e30, sum = 0.0;
    for (int b = 0; b < kBpmCount; ++b) {
        const double bpm = kBpmMin + b;
        // Obergrenze: Liegt sie beim Doppelten der Untergrenze, umfasst der Suchbereich
        // genau eine Oktave und ein Oktavfehler ist baulich unmöglich – so macht es das
        // Vorgängerprojekt Audio2Midi (MIN_BPM 70, MAX_BPM 140, mit dem Kommentar
        // "genau eine Oktave: so ist die Oktav-Zuordnung eindeutig"). Der Preis ist,
        // dass ein Stück über der Grenze nur noch halb so schnell erkannt wird.
        if (bpm > maxBpm_) {
            obs_[static_cast<size_t>(b)] = 0.0f;
            if (0.0 < mn) mn = 0.0;
            continue;
        }
        const double tau = 60.0 / (bpm * hopSec_);
        double r = 0.0;
        // Kammfilter über 4 Vielfache, Nachbar-Bins mitgezählt
        for (int a = 1; a <= 4; ++a)
            for (int k = 1 - a; k <= a - 1; ++k) {
                const int id = static_cast<int>(std::lround(a * tau + k));
                if (id > 0 && id <= maxLag) r += acf_[static_cast<size_t>(id)] / (2.0 * a - 1.0);
            }
        // Dazu die HALBE Periode (Achtelebene). Übernommen aus dem Vorgängerprojekt
        // Audio2Midi (realtime_bpm_key_midiclock.py, Funktion comb):
        //
        //     h = k // 2                             # halbe Periode (Achtelraster):
        //     s = s + 0.3 * max(acn[h], acn[h + 1])  # das echte Tempo hat sie,
        //                                            # ein 4/3-Alias (96 statt 72) nicht
        //
        // Der Gedanke: Wer im Achtelraster spielt, hat auch auf der halben Schlagdauer
        // eine Autokorrelationsspitze. Ein Tempo, das um 4/3 danebenliegt, hat sie nicht
        // – seine halbe Periode fällt auf keine Unterteilung. Genau dieser Prüfstein
        // fehlte hier, und genau diesen Fehler zeigte die Egmont-Ouvertüre (80 BPM, als
        // 106,6 BPM erkannt).
        if (halbGew_ > 0.0) {
            const int h = static_cast<int>(std::lround(tau * 0.5));
            if (h > 0 && h + 1 <= maxLag)
                r += halbGew_ * std::max(acf_[static_cast<size_t>(h)], acf_[static_cast<size_t>(h + 1)]);
        }
        // Vorgewicht: log-Gauß um das bevorzugte Tempo (Standard 120 BPM, sigma 0,6 Oktaven).
        // Es muss sein, weil der Kammfilter hohe Tempi bevorzugt: Für 144 BPM trifft das
        // zweite Vielfache genau den Schlag-Peak von 72 BPM, für 72 BPM liegen die
        // Vielfachen dagegen auf der Taktebene, wo seltener etwas steht.
        r *= std::exp(-0.5 * std::pow(std::log2(bpm / priorCenter_) / priorSigma_, 2.0));
        obs_[static_cast<size_t>(b)] = static_cast<float>(r);
        if (r < mn) mn = r;
    }
    for (int b = 0; b < kBpmCount; ++b) {
        obs_[static_cast<size_t>(b)] -= static_cast<float>(mn);
        sum += obs_[static_cast<size_t>(b)];
    }
    // Oktav-Korrektur: Der Kammfilter bevorzugt systematisch das doppelte Tempo, weil
    // dessen zweites Vielfaches genau auf den Schlag-Peak des halben Tempos fällt. Wird
    // die Hälfte trotzdem fast so gut bewertet, ist sie die musikalisch richtige Wahl.
    // Greifen kann das nur oberhalb des doppelten Mindesttempos (ab 140 BPM).
    // Sie greift nur am Maximum der Beobachtung. Über alle Stützstellen angewandt wäre
    // sie wirkungslos bis schädlich: Nach dem Abziehen des Minimums liegen viele Werte
    // bei null, und dort ist „die Hälfte ist fast so gut" immer erfüllt – das verschiebt
    // nur Rauschen (gemessen: das Testsignal rastete dann auf 82,8 statt 124 BPM ein).
    if (octFix_ > 0.0 && sum > 0) {
        int bb = 0;
        for (int b = 1; b < kBpmCount; ++b)
            if (obs_[static_cast<size_t>(b)] > obs_[static_cast<size_t>(bb)]) bb = b;
        const int hb = static_cast<int>(std::lround((kBpmMin + bb) / 2.0)) - kBpmMin;
        if (hb >= 0 && obs_[static_cast<size_t>(bb)] > 0.0f &&
            obs_[static_cast<size_t>(hb)] >= octFix_ * obs_[static_cast<size_t>(bb)]) {
            obs_[static_cast<size_t>(hb)] += obs_[static_cast<size_t>(bb)] * 0.8f;
            obs_[static_cast<size_t>(bb)] *= 0.2f;
        }
    }

    // Ohne Anschläge oder vor ca. 4 s Musik: Tempo unverändert lassen
    if (sum <= 0 || !active_ || warm_ < 350) return;

    double mx = 0.0;
    for (int b = 0; b < kBpmCount; ++b) {
        obs_[static_cast<size_t>(b)] = static_cast<float>(obs_[static_cast<size_t>(b)] / sum);
        if (obs_[static_cast<size_t>(b)] > mx) mx = obs_[static_cast<size_t>(b)];
    }
    conf_ = mx * kBpmCount;  // 1 = flach, groß = eindeutig

    if (!haveDelta_) {
        for (int b = 0; b < kBpmCount; ++b) delta_[static_cast<size_t>(b)] = obs_[static_cast<size_t>(b)];
        haveDelta_ = true;
    } else {
        std::vector<double> d(kBpmCount, 0.0);
        double s = 0.0;
        for (int i = 0; i < kBpmCount; ++i) {
            double m = 0.0;
            const auto& Ti = trans_[static_cast<size_t>(i)];
            for (int j = 0; j < kBpmCount; ++j) {
                const double v = delta_[static_cast<size_t>(j)] * Ti[static_cast<size_t>(j)];
                if (v > m) m = v;
            }
            d[static_cast<size_t>(i)] = m * obs_[static_cast<size_t>(i)];
            s += d[static_cast<size_t>(i)];
        }
        if (s <= 0) s = 1.0;
        for (int i = 0; i < kBpmCount; ++i) delta_[static_cast<size_t>(i)] = d[static_cast<size_t>(i)] / s;
    }

    int bi = 0;
    for (int i = 1; i < kBpmCount; ++i)
        if (delta_[static_cast<size_t>(i)] > delta_[static_cast<size_t>(bi)]) bi = i;
    double fb = bi;
    if (bi > 0 && bi < kBpmCount - 1) {
        // parabolische Feininterpolation zwischen den 1-BPM-Stützstellen
        const double a = delta_[static_cast<size_t>(bi - 1)], b = delta_[static_cast<size_t>(bi)],
                     c = delta_[static_cast<size_t>(bi + 1)];
        const double den = a - 2.0 * b + c;
        if (den < 0) fb = bi + 0.5 * (a - c) / den;
    }
    bpm_ = kBpmMin + fb;
    tau_ = 60.0 / (bpm_ * hopSec_);
    est_.push_back(bpm_);
    if (est_.size() > 4) est_.erase(est_.begin());
    if (onTempo) onTempo(lastT_, bpm_, conf_);
}

void BeatTracker::feed(double tbMs, double nowMs) {
    const double tp = tbMs - 8.0;  // Frame-Mitte statt Frame-Ende
    const double P = 60000.0 / bpm_;
    if (onPredict) onPredict(tp);

    if (active_) {
        ++good_;
        idle_ = 0;
    } else {
        ++idle_;
    }

    if (!locked_) {
        bool stable = false;
        if (est_.size() >= 4) {
            const double lo = *std::min_element(est_.begin(), est_.end());
            const double hi = *std::max_element(est_.begin(), est_.end());
            stable = lo > 0 && hi / lo < 1.02;
        }
        // Einrasten erst nach 6 aktiven Vorhersagen und 4 stabilen Tempo-Schätzungen
        if (active_ && good_ >= 6 && stable) {
            locked_ = true;
            hist_.clear();
            oscP_ = P;
            oscNext_ = tp;
            while (oscNext_ < nowMs + leadMs_ + 0.3 * P) oscNext_ += P;
        }
        return;
    }
    if (!active_) {
        // Schwungrad: ohne Aktivität weiterlaufen, erst nach ca. 30 s entrasten
        if (idle_ > 60) {
            locked_ = false;
            good_ = 0;
        }
        return;
    }

    // Tempo: kleine Änderungen sanft folgen, große erst nach 12 Schlägen in Folge
    if (std::fabs(P - oscP_) / oscP_ < 0.04) {
        oscP_ += (P - oscP_) * 0.15;
        tOut_ = 0;
    } else {
        if (tOut_ && std::fabs(P - tCand_) / tCand_ < 0.03) {
            ++tOut_;
        } else {
            tOut_ = 1;
            tCand_ = P;
        }
        if (tOut_ >= 12) {
            oscP_ = P;
            tOut_ = 0;
            hist_.clear();
        }
    }

    // Phase: kleine Abweichungen ausregeln, große erst nach 8 Schlägen in Folge
    double e = tp - oscNext_;
    e -= std::round(e / oscP_) * oscP_;
    if (std::fabs(e) < oscP_ * 0.12) {
        if (onPhase) onPhase(tp, e, 0);
        oscNext_ += e * phaseGain_;
        pOut_ = 0;
        // Feinabgleich des Tempos: Ausgleichsgerade durch die letzten 16 Schlagzeitpunkte
        hist_.push_back(tp);
        if (hist_.size() > 16) hist_.erase(hist_.begin());
        if (hist_.size() >= 8) {
            double sk = 0, st = 0, skk = 0, skt = 0;
            const int n = static_cast<int>(hist_.size());
            for (int i = 0; i < n; ++i) {
                const double k = std::round((hist_[static_cast<size_t>(i)] - hist_[0]) / oscP_);
                sk += k;
                st += hist_[static_cast<size_t>(i)];
                skk += k * k;
                skt += k * hist_[static_cast<size_t>(i)];
            }
            const double den = n * skk - sk * sk;
            const double sl = den != 0 ? (n * skt - sk * st) / den : oscP_;
            if (std::fabs(sl - oscP_) / oscP_ < 0.03) oscP_ += (sl - oscP_) * 0.3;
        }
    } else {
        // Große Abweichung. Liegt sie genau auf einer Unterteilung des Schlags
        // (eine Sechzehntel = P/4 oder eine Achtel = P/2), ist es fast immer ein
        // metrischer Versatz: In Passagen ohne Kick rastet die Vorhersage gern auf
        // die Hi-Hats. Solche Sprünge brauchen deutlich mehr Bestätigungen, sonst
        // folgt der Taktgeber einem Raster, das gar nicht der Schlag ist.
        // Gemessen am Testsignal: ohne diese Regel wanderte die Phase im Refrain um
        // bis zu 103 ms ab.
        const double frac = std::fabs(e) / oscP_;
        const bool metrical = (frac > 0.19 && frac < 0.31) || frac > 0.44;
        const int need = metrical ? kPhaseHoldMetrical : kPhaseHold;
        if (++pOut_ >= need) {
            if (onPhase) onPhase(tp, e, 2);
            // Nach so vielen gleichlautenden Meldungen ganz übernehmen: eine halbe
            // Korrektur ließe einen Rest zurück, den der sanfte Zweig danach
            // vollends nachzieht – also genau der Sprung, der vermieden werden soll.
            oscNext_ += e;
            pOut_ = 0;
            hist_.clear();
        } else if (onPhase) {
            onPhase(tp, e, 1);
        }
    }
}

}  // namespace bb
