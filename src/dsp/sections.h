// Abschnittserkennung (Strophe/Refrain, Break, Drop): 10 Messungen pro Sekunde aus
// Lautstärke, 6 Frequenzbändern und Anschlagsdichte; verglichen wird der aktuelle,
// über 1 s geglättete Wert mit Mittel und Streuung der 8 s davor.
// Portiert aus sectionTrack der HTML-Version.
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace bb {

class Sections {
public:
    static constexpr int kFeat = 8;  // Lautstärke + 6 Bänder + Anschlagsdichte

    Sections();
    void reset();

    // nowMs: Zeit (ms); spec: Byte-Spektrum des 2048er-Analysers; binHz: Breite eines Bins;
    // onsetsLast2s: Zahl der Anschläge in den letzten 2 s.
    // Rückgabe: true, wenn ein Abschnittswechsel erkannt wurde.
    bool update(double nowMs, const std::vector<uint8_t>& spec, double binHz, int onsetsLast2s);

    double novelty() const { return novelty_; }
    // Diagnose: letzte Merkmalswerte, Vergleichsmittel, Streuung und z-Werte
    const std::array<float, kFeat>& lastFeatures() const { return lastS_; }
    const std::array<double, kFeat>& lastMean() const { return lastL_; }
    const std::array<double, kFeat>& lastSd() const { return lastSd_; }
    bool ready() const { return buf_.size() >= 95; }
    double lastSectionMs() const { return lastSection_; }
    void setSensitivity(double s) { sens_ = s; }  // 0..1, Standard 0,5

private:
    static constexpr double kEdges[7] = {20, 120, 400, 1500, 4000, 10000, 16000};
    std::deque<std::array<float, kFeat>> raw_;  // letzte 10 Messungen (1 s) für die Glättung
    std::deque<std::array<float, kFeat>> buf_;  // letzte 100 geglättete Messungen (10 s)
    double t_ = -1e9, lastSection_ = -1e9, novelty_ = 0.0, sens_ = 0.5;
    std::array<float, kFeat> lastS_{};
    std::array<double, kFeat> lastL_{}, lastSd_{};
};

}  // namespace bb
