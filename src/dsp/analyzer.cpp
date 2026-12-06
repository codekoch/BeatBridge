#include "dsp/analyzer.h"

#include <algorithm>
#include <cmath>

namespace bb {

void StateBuffer::publish(const AnalyzerState& s) {
    const uint32_t cur = seq_.load(std::memory_order_relaxed);
    uint32_t w = (cur & 3u) + 1u;
    if (w > 2u) w = 0u;
    slots_[w] = s;
    seq_.store((((cur >> 2) + 1u) << 2) | w, std::memory_order_release);
}

AnalyzerState StateBuffer::read() const {
    for (int i = 0; i < 8; ++i) {
        const uint32_t a = seq_.load(std::memory_order_acquire);
        AnalyzerState out = slots_[a & 3u];
        const uint32_t b = seq_.load(std::memory_order_acquire);
        if (a == b) return out;
    }
    return slots_[seq_.load(std::memory_order_acquire) & 3u];
}

Analyzer::Analyzer(double sampleRate)
    : sr_(sampleRate),
      odf_(sampleRate),
      chroma_(sampleRate),
      anaV_(2048, sampleRate, 0.55, -90.0, -15.0),
      anaB_(1024, sampleRate, 0.0, -100.0, -30.0),
      tracker_(sampleRate, OdfCore::kHop) {
    hopVis_ = std::max(1, static_cast<int>(std::lround(sampleRate / 60.0)));
    prevB_.assign(static_cast<size_t>(anaB_.bins()), 0.0f);
    instr_.onHit = [this](Instrument i, double t) {
        if (onInstrument) onInstrument(i, t);
    };
    tracker_.onTempo = [this](double t, double bpm, double conf) {
        if (onTempo) onTempo(t, bpm, conf);
    };
    reset();
}

void Analyzer::reset() {
    odf_.reset();
    chroma_.reset();
    anaV_.reset();
    anaB_.reset();
    tracker_.reset();
    instr_.reset();
    sections_.reset();
    key_.reset();
    std::fill(prevB_.begin(), prevB_.end(), 0.0f);
    fluxHist_.clear();
    onsets_.clear();
    fluxMax_ = 0.0;
    lastOnset_ = -1e9;
    bMax_ = mMax_ = hMax_ = 0.1;
    sB_ = sM_ = sH_ = sL_ = 0.0;
    acc_ = 0.0;
    beatCount_ = 0;
    lastBeat_ = -1e9;
    visAcc_ = 0;
    totalSamples_ = 0;
    state_ = AnalyzerState{};
}

void Analyzer::process(const float* mono, int n) {
    int i = 0;
    while (i < n) {
        const int m = std::min(n - i, hopVis_ - visAcc_);

        odf_.feed(mono + i, m, [this](const OdfFrame& fr) {
            const double tMs = fr.endSample / sr_ * 1000.0 + wallOffset_;
            tracker_.sample(tMs, fr.odf);
            instr_.sample(tMs, fr.bKick, fr.bSnare, fr.bHat, fr.bBody);
        });
        // Vor der FFT abbiegen, nicht erst bei der Auswertung: Der teure Teil steckt
        // in chroma_.feed selbst.
        if (keyOn_) {
            chroma_.feed(mono + i, m, [this](const ChromaFrame& fr) {
                const double tMs = fr.endSample / sr_ * 1000.0 + wallOffset_;
                if (key_.sample(tMs, fr.chroma, fr.bass) && onKeyChange) onKeyChange(tMs, key_.key());
            });
        }
        anaV_.push(mono + i, m);
        anaB_.push(mono + i, m);

        totalSamples_ += m;
        visAcc_ += m;
        i += m;
        if (visAcc_ >= hopVis_) {
            visAcc_ = 0;
            visualTick();
        }
    }
}

namespace {
// Mittlerer Bytewert eines Frequenzbereichs, wie band() der HTML-Version
double bandAvg(const std::vector<uint8_t>& arr, double hz, double f0, double f1) {
    const int a = std::max(1, static_cast<int>(std::floor(f0 / hz)));
    const int b = std::min(static_cast<int>(arr.size()) - 1, static_cast<int>(std::ceil(f1 / hz)));
    if (b < a) return 0.0;
    double s = 0.0;
    for (int i = a; i <= b; ++i) s += arr[static_cast<size_t>(i)];
    return s / ((b - a + 1) * 255.0);
}
}  // namespace

void Analyzer::visualTick() {
    const double dt = static_cast<double>(hopVis_) / sr_;
    const double now = wallMs();

    anaV_.update();
    anaB_.update();
    const std::vector<uint8_t>& freqV = anaV_.bytes();
    const double hzV = anaV_.binHz(), hzB = anaB_.binHz();

    // Abschnittserkennung (Reihenfolge wie in der HTML-Version: vor der Kick-Erkennung)
    int oc = 0;
    for (auto it = onsets_.rbegin(); it != onsets_.rend() && now - *it < 2000.0; ++it) ++oc;
    const bool secHit = sections_.update(now, freqV, hzV, oc);
    if (onNovelty) onNovelty(now, sections_.novelty());
    if (secHit && onSection) onSection(now);

    // Pegel: Hüllkurven steigen sofort und fallen langsam, mit automatischer Anpassung
    const double bass = bandAvg(freqV, hzV, 20, 150);
    const double mid = bandAvg(freqV, hzV, 150, 2000);
    const double high = bandAvg(freqV, hzV, 2000, 12000);
    bMax_ = std::max(std::max(bass, bMax_ * 0.998), 0.05);
    mMax_ = std::max(std::max(mid, mMax_ * 0.998), 0.05);
    hMax_ = std::max(std::max(high, hMax_ * 0.998), 0.05);
    const double nb = bass / bMax_, nm = mid / mMax_, nh = high / hMax_;
    const double kd = std::min(1.0, dt * 9.0);
    sB_ = nb > sB_ ? nb : sB_ + (nb - sB_) * kd;
    sM_ = nm > sM_ ? nm : sM_ + (nm - sM_) * kd;
    sH_ = nh > sH_ ? nh : sH_ + (nh - sH_) * kd;
    sL_ += ((nb + nm + nh) / 3.0 - sL_) * std::min(1.0, dt * 6.0);

    // Spektraler Fluss im Kick-Bereich (30-150 Hz) für die einfache Kick-Erkennung,
    // die die Anschlagsdichte der Abschnittserkennung und den Zusatzakzent speist
    const std::vector<float>& lin = anaB_.linear();
    const int a = std::max(1, static_cast<int>(std::floor(30.0 / hzB)));
    const int b = std::min(static_cast<int>(lin.size()) - 1, static_cast<int>(std::ceil(150.0 / hzB)));
    double flux = 0.0;
    for (int k = a; k <= b; ++k) {
        const double v = lin[static_cast<size_t>(k)];
        const double d = v - prevB_[static_cast<size_t>(k)];
        if (d > 0) flux += d;
        prevB_[static_cast<size_t>(k)] = static_cast<float>(v);
    }
    const int n = static_cast<int>(fluxHist_.size());
    if (n > 10) {
        double mean = 0.0, sd = 0.0;
        for (float x : fluxHist_) mean += x;
        mean /= n;
        for (float x : fluxHist_) sd += (x - mean) * (x - mean);
        sd = std::sqrt(sd / n);
        const double thr = mean + (2.6 - kickSens_ / 100.0 * 2.1) * sd;
        if (flux > thr && flux > fluxMax_ * 0.12 && flux > 1e-5 && now - lastOnset_ > 230.0)
            onOnset(now, std::min(3.0, flux / std::max(thr, 1e-9)));
    }
    fluxMax_ = std::max(flux, fluxMax_ * 0.999);
    fluxHist_.push_back(static_cast<float>(flux));
    if (fluxHist_.size() > 60) fluxHist_.pop_front();

    // Taktgeber: Schläge auslösen (ohne Vorlauf; den rechnet die Grafik selbst dazu)
    if (tracker_.locked()) {
        int g = 0;
        while (now >= tracker_.oscNextMs() && g++ < 4) {
            ++beatCount_;
            lastBeat_ = now;
            tracker_.advanceBeat();
            if (onBeat) onBeat(tracker_.oscNextMs() - tracker_.oscPeriodMs());
        }
    }
    const double kb = std::exp(-dt * 5.5);
    acc_ *= kb;

    while (!onsets_.empty() && now - onsets_.front() > 9000.0) onsets_.pop_front();

    // --- Zustand veröffentlichen ---
    AnalyzerState s;
    s.tMs = now;
    s.periodMs = tracker_.oscPeriodMs();
    s.bpm = s.periodMs > 0 ? 60000.0 / s.periodMs : 0.0;
    s.trackerBpm = tracker_.trackerBpm();
    s.locked = tracker_.locked();
    s.active = tracker_.active();
    s.confidence = tracker_.confidence();
    double nb2 = tracker_.oscNextMs();
    if (s.periodMs > 0 && nb2 < now) nb2 += std::ceil((now - nb2) / s.periodMs) * s.periodMs;
    s.nextBeatInMs = s.locked ? nb2 - now : 0.0;
    s.oscNextMs = nb2;
    s.beatCount = beatCount_;
    s.level = sL_;
    s.bassEnv = sB_;
    s.midEnv = sM_;
    s.highEnv = sH_;
    s.kickAge = now - instr_.lastHitMs(Instrument::Kick);
    s.snareAge = now - instr_.lastHitMs(Instrument::Snare);
    s.hatAge = now - instr_.lastHitMs(Instrument::Hat);
    s.kickAmp = instr_.lastAmp(Instrument::Kick);
    s.snareAmp = instr_.lastAmp(Instrument::Snare);
    s.hatAmp = instr_.lastAmp(Instrument::Hat);
    s.sectionAge = now - sections_.lastSectionMs();
    s.novelty = sections_.novelty();
    s.keyIndex = keyOn_ ? key_.key() : -1;
    s.keyCorr = key_.correlation();
    s.keyConf = key_.confidence();
    s.keyMargin = key_.margin();
    s.keyRootConf = key_.rootConfidence();
    s.keyRootHold = key_.rootHold();
    s.keyRootMargin = key_.rootMargin();
    s.binHz = hzV;
    s.specBins = std::min(static_cast<int>(freqV.size()), 1024);
    for (int k = 0; k < s.specBins; ++k) s.freq[k] = freqV[static_cast<size_t>(k)];
    state_ = s;
    pub_.publish(s);
}

void Analyzer::onOnset(double nowMs, double w) {
    lastOnset_ = nowMs;
    onsets_.push_back(nowMs);
    if (tracker_.locked()) {
        // Kick abseits des vorhergesagten Rasters (Synkope): kleiner Zusatzakzent
        const double P = tracker_.oscPeriodMs();
        double dn = std::fmod(tracker_.oscNextMs() - nowMs, P);
        if (dn < 0) dn += P;
        if (std::min(dn, P - dn) > P * 0.2) acc_ = 0.55;
    }
    (void)w;
}

AnalyzerState Analyzer::snapshot() const { return pub_.read(); }

}  // namespace bb
