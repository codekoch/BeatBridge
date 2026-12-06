// Offline-Messprogramm: schickt eine WAV-Datei durch dieselbe DSP-Bibliothek, die
// BeatBridge.exe benutzt, und misst gegen die bekannten Zeitpunkte des Testsignals.
//
// Aufruf: bb_offline <datei> [begleitdatei.truth.txt] [-v] [--prior <bpm> <oktaven>] [--snareverh <f>] [--snarediag]
// Datei: WAV, MP3, M4A, WMA, FLAC - alles, was Windows dekodieren kann
// Ohne Begleitdatei wird nur der Verlauf berichtet (für echte Musik).
//
// Gemessen wird, was das Konzept (Abschnitt 10) verlangt:
//   - erkannte BPM nach dem Einrasten (Minimum/Maximum/Mittel)
//   - Abweichung der vorhergesagten Schläge (Median, 90 %, Maximum),
//     getrennt für Passagen mit und ohne Kick
//   - Instrumente: Anteil erkannt / davon richtig (Toleranz 35 ms)
//   - Abschnittswechsel und Tonart
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "audio/media_file.h"
#include "audio/wav_file.h"
#include "dsp/analyzer.h"

namespace {

struct Truth {
    double bpm = 0;
    int keyIndex = -1;
    std::string keyName;
    std::vector<double> beats, kicks, claps, hats, sections, changes;
    bool valid = false;
};

Truth readTruth(const std::string& path) {
    Truth t;
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f) return t;
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        char tag[32] = {0};
        double v = 0;
        if (std::sscanf(line, "%31s %lf", tag, &v) < 1) continue;
        const std::string s = tag;
        if (s == "bpm") t.bpm = v;
        else if (s == "keyindex") t.keyIndex = static_cast<int>(v);
        else if (s == "key") { char nm[64] = {0}; if (std::sscanf(line, "%31s %63s", tag, nm) == 2) t.keyName = nm; }
        else if (s == "beat") t.beats.push_back(v);
        else if (s == "kick") t.kicks.push_back(v);
        else if (s == "clap") t.claps.push_back(v);
        else if (s == "hat") t.hats.push_back(v);
        else if (s == "section") t.sections.push_back(v);
        else if (s == "change") t.changes.push_back(v);
    }
    std::fclose(f);
    t.valid = !t.beats.empty();
    return t;
}

double nearestDist(const std::vector<double>& xs, double t) {
    if (xs.empty()) return 1e9;
    const auto it = std::lower_bound(xs.begin(), xs.end(), t);
    double d = 1e9;
    if (it != xs.end()) d = std::min(d, *it - t);
    if (it != xs.begin()) d = std::min(d, t - *(it - 1));
    return d;
}

// Naechstgelegener Wert (nicht der Abstand) - fuer das Raster des Haupttaktgebers
double nearest(const std::vector<double>& xs, double t) {
    if (xs.empty()) return t;
    double best = xs[0];
    for (double x : xs)
        if (std::fabs(x - t) < std::fabs(best - t)) best = x;
    return best;
}

double quantile(std::vector<double> v, double q) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    const double idx = q * (v.size() - 1);
    const size_t lo = static_cast<size_t>(std::floor(idx));
    const size_t hi = static_cast<size_t>(std::ceil(idx));
    return v[lo] + (v[hi] - v[lo]) * (idx - lo);
}

struct Match {
    double recall = 0, precision = 0;
    int detected = 0, truthCount = 0, correct = 0;
};

Match matchEvents(const std::vector<double>& det, const std::vector<double>& truth, double tolMs) {
    Match m;
    m.detected = static_cast<int>(det.size());
    m.truthCount = static_cast<int>(truth.size());
    const double tol = tolMs / 1000.0;
    // erkannt: wie viele echte Ereignisse haben einen Treffer in der Nähe
    int hit = 0;
    for (double t : truth)
        if (nearestDist(det, t) <= tol) ++hit;
    // richtig: wie viele Treffer liegen bei einem echten Ereignis
    for (double t : det)
        if (nearestDist(truth, t) <= tol) ++m.correct;
    m.recall = truth.empty() ? 0 : 100.0 * hit / truth.size();
    m.precision = det.empty() ? 0 : 100.0 * m.correct / det.size();
    return m;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("Aufruf: bb_offline <datei> [begleitdatei.truth.txt] [-v] [--prior <bpm> <oktaven>]\n  Datei: WAV, MP3, M4A, WMA, FLAC - alles, was Windows dekodieren kann\n");
        return 2;
    }
    const std::string wavPath = argv[1];
    // Zweites Argument ist die Begleitdatei, aber nur wenn es kein Schalter ist
    const bool hatTruthArg = argc > 2 && argv[2][0] != '-';
    std::string truthPath = hatTruthArg ? argv[2] : wavPath.substr(0, wavPath.find_last_of('.')) + ".truth.txt";

    bb::WavData wav;
    std::string err;
    if (!bb::readAudio(wavPath, wav, err)) {
        std::printf("Fehler: %s\n", err.c_str());
        return 1;
    }
    const Truth truth = readTruth(truthPath);

    std::printf("Datei:       %s\n", wavPath.c_str());
    std::printf("Format:      %.0f Hz, %d Kanal/Kanäle, %d Bit, %.1f s\n", wav.sampleRate, wav.channels, wav.bits,
                wav.mono.size() / wav.sampleRate);
    if (truth.valid)
        std::printf("Zeitpunkte:  %s (%zu Schläge, Soll %.2f BPM, Soll-Tonart %s)\n", truthPath.c_str(),
                    truth.beats.size(), truth.bpm, truth.keyName.empty() ? "–" : truth.keyName.c_str());
    else
        std::printf("Zeitpunkte:  keine Begleitdatei – nur Verlauf\n");

    bb::Analyzer an(wav.sampleRate);
    an.setWallOffsetMs(0.0);  // offline ist die Wanduhr die Audiozeit

    std::vector<double> predBeats;                 // Schläge des Taktgebers (s)
    std::vector<double> predBpm;                   // Tempo zu jedem Schlag
    std::vector<double> detKick, detSnare, detHat; // erkannte Anschläge (s)
    std::vector<double> detSections;               // erkannte Abschnittswechsel (s)
    std::vector<std::pair<double, int>> keyChanges;
    std::vector<std::pair<double, double>> tempoLog;
    double lockAt = -1;

    an.onBeat = [&](double ms) {
        predBeats.push_back(ms / 1000.0);
        predBpm.push_back(an.tracker().oscPeriodMs() > 0 ? 60000.0 / an.tracker().oscPeriodMs() : 0.0);
        if (lockAt < 0) lockAt = ms / 1000.0;
    };
    an.onInstrument = [&](bb::Instrument i, double ms) {
        const double t = ms / 1000.0;
        if (i == bb::Instrument::Kick) detKick.push_back(t);
        else if (i == bb::Instrument::Snare) detSnare.push_back(t);
        else detHat.push_back(t);
    };
    // Alle Bandwerte je Frame, damit sich zu jeder Fehlmeldung nachsehen laesst,
    // wie Snare-, Hi-Hat- und Koerperband dort standen.
    struct BandRow { double t, kick, snare, hat, body; };
    std::vector<BandRow> bandLog;
    an.instruments().onBands = [&](double ms, double k, double sn, double h, double bo) {
        bandLog.push_back({ms / 1000.0, k, sn, h, bo});
    };
    an.onSection = [&](double ms) { detSections.push_back(ms / 1000.0); };
    an.onKeyChange = [&](double ms, int k) { keyChanges.emplace_back(ms / 1000.0, k); };
    an.onTempo = [&](double ms, double bpm, double) { tempoLog.emplace_back(ms / 1000.0, bpm); };
    std::vector<std::tuple<double, double, int>> phaseLog;
    an.tracker().onPhase = [&](double ms, double e, int branch) { phaseLog.emplace_back(ms / 1000.0, e, branch); };
    // Zeit, Tonart, Sicherheit der Tonart, Abstand, Sicherheit des Grundtons
    std::vector<std::tuple<double, int, double, double, double, double, double, double>> keyTrace;
    double nextKeyTrace = 5000.0;
    std::vector<std::pair<double, double>> novLog;
    bool verbose = false;
    bool snareDiag = false;
    double snareVerh = -1.0;     // < 0 = Standard der Bibliothek unangetastet
    double phaseGain = -1.0;   // --phasen: Staerke der Phasenregelung (Standard 0,35)
    double odfT = -1.0, odfM = -1.0, odfH = -1.0;  // --odfgew: Bandgewichtung der ODF
    // --kickversatz: Fensterlaenge, Mindestzahl, Nachfuehrung, Annahmefenster der
    // nachgebildeten Kick-PLL. Muss mit KPLL in web/beat-visualizer.html uebereinstimmen.
    double kvN = 16, kvMin = 6, kvGain = 0.25, kvRaster = 0.18, kvTot = 0.0;
    double snareKoerper = -1.0;  // Obergrenze Koerper/Snare, < 0 = unangetastet
    // Vorgewicht: Ohne --prior bleibt der Standard des Trackers unangetastet.
    //
    // Hier stand 120, waehrend der Tracker (und damit die exe) 110 verwendet - das
    // Messwerkzeug hat also nie das gemessen, was die exe tut. Aufgefallen ist es erst
    // an Egmont: ohne Schalter 160 BPM, mit "--prior 110 0.6" dagegen 106,6 BPM, und
    // nur Letzteres entsprach dem, was der Nutzer in der exe sah.
    double priorC = 0.0, priorS = 0.6;
    double sollBpm = 0.0;  // --soll: erwartetes Tempo fuer die Auswertung
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "-v") == 0) verbose = true;
        else if (std::strcmp(argv[i], "--bassgew") == 0 && i + 1 < argc) {
            an.setKeyBassWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--profil") == 0 && i + 1 < argc) {
            an.setKeyProfile(std::atoi(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--dauer") == 0 && i + 1 < argc) {
            an.setKeyDurationWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--kadenz") == 0 && i + 1 < argc) {
            an.setKeyCadenceWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--grundgew") == 0 && i + 1 < argc) {
            an.setKeyRootWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--quintgew") == 0 && i + 1 < argc) {
            an.setKeyFifthWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--stimmung") == 0 && i + 1 < argc) {
            // Schwelle fuer die Stimmungskorrektur; ein Wert ueber 1 schaltet sie ab
            an.setTuningThreshold(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--terzgew") == 0 && i + 1 < argc) {
            an.setKeyThirdWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--terz") == 0 && i + 1 < argc) {
            an.setFifthHarmonicWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--soll") == 0 && i + 1 < argc) {
            sollBpm = std::atof(argv[i + 1]);
            ++i;
        }
        else if (std::strcmp(argv[i], "--halb") == 0 && i + 1 < argc) {
            an.tracker().setHalfPeriodWeight(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--maxbpm") == 0 && i + 1 < argc) {
            an.tracker().setMaxBpm(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--okt") == 0 && i + 1 < argc) {
            an.tracker().setOctaveFix(std::atof(argv[i + 1]));
            ++i;
        }
        else if (std::strcmp(argv[i], "--snareverh") == 0 && i + 1 < argc) {
            snareVerh = std::atof(argv[i + 1]);
            ++i;
        }
        else if (std::strcmp(argv[i], "--snarediag") == 0) snareDiag = true;
        else if (std::strcmp(argv[i], "--snarekoerper") == 0 && i + 1 < argc) {
            snareKoerper = std::atof(argv[i + 1]);
            ++i;
        }
        else if (std::strcmp(argv[i], "--kickversatz") == 0 && i + 4 < argc) {
            kvN = std::atof(argv[i + 1]);
            kvMin = std::atof(argv[i + 2]);
            kvGain = std::atof(argv[i + 3]);
            kvRaster = std::atof(argv[i + 4]);
            i += 4;
            // optionaler fuenfter Wert: Totzone in Sekunden
            if (i + 1 < argc && argv[i + 1][0] != '-') { kvTot = std::atof(argv[i + 1]); ++i; }
        }
        else if (std::strcmp(argv[i], "--odfgew") == 0 && i + 3 < argc) {
            odfT = std::atof(argv[i + 1]);
            odfM = std::atof(argv[i + 2]);
            odfH = std::atof(argv[i + 3]);
            i += 3;
        }
        else if (std::strcmp(argv[i], "--phasen") == 0 && i + 1 < argc) {
            phaseGain = std::atof(argv[i + 1]);
            ++i;
        }
        else if (std::strcmp(argv[i], "--prior") == 0 && i + 2 < argc) {
            priorC = std::atof(argv[i + 1]);
            priorS = std::atof(argv[i + 2]);
            i += 2;
        }
    }
    if (odfT > 0.0) an.setBandWeights(odfT, odfM, odfH);
    if (phaseGain > 0.0) an.setPhaseGain(phaseGain);
    if (priorC > 0.0) an.tracker().setTempoPrior(priorC, priorS);
    if (snareVerh >= 0.0) an.instruments().setSnareHatRatio(snareVerh);
    if (snareKoerper >= 0.0) an.instruments().setSnareBodyMax(snareKoerper);
    an.setKeyChordTracking(true);   // Akkorde immer mitschreiben (Diagnose)
    double lastDump = -1e9;
    // Was die exe an den Deluge senden würde: Die Tonart wechselt und die Sicherheit des
    // Grundtons erreicht die Mindestsicherheit. Dieselbe Regel wie in sendRoot().
    std::vector<std::tuple<double, int, int, double>> sends;  // Zeit, Tonart, Grundton, Sicherheit
    int lastSentPc = -1;
    an.onNovelty = [&](double ms, double v) {
        {
            // Dieselbe Regel wie in sendRoot(): Verglichen wird der gesendete GRUNDTON
            // (Paralleltonarten ergeben dieselbe Note), und gesendet wird, sobald die
            // Sicherheit reicht ODER der Grundton 20 s ununterbrochen vorn liegt.
            const int k = an.key().key();
            const int pc = (k >= 12) ? (k % 12 + 3) % 12 : k % 12;
            if (k >= 0 && pc != lastSentPc &&
                (an.key().rootConfidence() >= 0.80 || an.key().rootHold() >= 20.0)) {
                sends.emplace_back(ms / 1000.0, k, pc, an.key().rootConfidence());
                lastSentPc = pc;
            }
        }
        if (novLog.empty() || ms - novLog.back().first >= 95.0) novLog.emplace_back(ms, v);
        if (ms >= nextKeyTrace) {
            nextKeyTrace = ms + 5000.0;
            keyTrace.emplace_back(ms / 1000.0, an.key().key(), an.key().confidence(), an.key().margin(),
                                  an.key().rootConfidence(), an.key().rootMargin(),
                                  an.key().currentCorrelation(), an.key().rootHold());
        }
        if (verbose && an.sections().ready() && ms - lastDump >= 2000.0) {
            lastDump = ms;
            std::printf("  %6.2f s  Abstand %.2f | ", ms / 1000.0, v);
            for (int i = 0; i < bb::Sections::kFeat; ++i)
                std::printf("%d: %.3f/%.3f/s%.3f  ", i, an.sections().lastFeatures()[static_cast<size_t>(i)],
                            an.sections().lastMean()[static_cast<size_t>(i)], an.sections().lastSd()[static_cast<size_t>(i)]);
            std::printf("\n");
        }
    };

    // In Blöcken von 10 ms einspeisen, wie ein WASAPI-Paket
    const int block = static_cast<int>(wav.sampleRate / 100.0);
    for (size_t i = 0; i < wav.mono.size(); i += static_cast<size_t>(block)) {
        const int n = static_cast<int>(std::min(static_cast<size_t>(block), wav.mono.size() - i));
        an.process(wav.mono.data() + i, n);
    }

    std::printf("\n--- Takt ---\n");
    if (predBeats.empty()) {
        std::printf("Kein Takt erkannt.\n");
    } else {
        std::printf("Eingerastet nach:   %.2f s (%zu Schläge ausgelöst)\n", lockAt, predBeats.size());
        // BPM-Anzeige nach dem Einrasten: die ersten 2 s nach dem Einrasten auslassen
        std::vector<double> bpmAfter;
        for (size_t i = 0; i < predBeats.size(); ++i)
            if (predBeats[i] > lockAt + 2.0) bpmAfter.push_back(predBpm[i]);
        if (!bpmAfter.empty()) {
            const double mn = *std::min_element(bpmAfter.begin(), bpmAfter.end());
            const double mx = *std::max_element(bpmAfter.begin(), bpmAfter.end());
            double mean = 0;
            for (double v : bpmAfter) mean += v;
            mean /= bpmAfter.size();
            std::printf("BPM-Anzeige:        %.1f – %.1f (Mittel %.2f)\n", mn, mx, mean);
            // Stabilitaet ist fuer die MIDI-Clock wichtiger als die richtige Oktave:
            // ein fest doppeltes Tempo laesst sich am Geraet halbieren, ein springendes nicht.
            std::vector<double> sortiert = bpmAfter;
            std::sort(sortiert.begin(), sortiert.end());
            const double med = sortiert[sortiert.size() / 2];
            size_t nahAmMedian = 0;
            for (double v : bpmAfter)
                if (std::fabs(v - med) <= 0.02 * med) ++nahAmMedian;
            std::printf("Median:             %.2f BPM, davon %.0f %% innerhalb 2 %% (Stabilitaet)\n",
                        med, 100.0 * nahAmMedian / bpmAfter.size());
            if (sollBpm > 0) {
                const double ver[5] = {1.0, 2.0, 0.5, 1.5, 2.0 / 3.0};
                const char* nam[5] = {"Soll", "doppelt", "halb", "anderthalb", "zwei Drittel"};
                std::printf("Gegen Soll %.1f BPM: ", sollBpm);
                for (int j = 0; j < 5; ++j) {
                    size_t n = 0;
                    for (double v : bpmAfter)
                        if (std::fabs(v - sollBpm * ver[j]) <= 0.02 * sollBpm * ver[j]) ++n;
                    if (n > 0) std::printf("%s %.0f %%  ", nam[j], 100.0 * n / bpmAfter.size());
                }
                std::printf("\n");
            }
        }
        if (truth.valid) {
            // Abweichung der Schläge, getrennt nach Passagen mit und ohne Kick
            std::vector<double> allDev, withKick, noKick;
            for (double t : predBeats) {
                if (t <= lockAt + 2.0) continue;
                const double d = nearestDist(truth.beats, t) * 1000.0;
                if (d > 400) continue;  // kein Bezugsschlag in der Nähe
                allDev.push_back(d);
                // "mit Kick": beim nächstgelegenen echten Schlag liegt ein Kick
                const bool kickHere = nearestDist(truth.kicks, t) < 0.12;
                (kickHere ? withKick : noKick).push_back(d);
            }
            auto report = [](const char* name, const std::vector<double>& v) {
                if (v.empty()) {
                    std::printf("%-20s –\n", name);
                    return;
                }
                std::printf("%-20s Median %5.1f ms, 90 %% %5.1f ms, Maximum %6.1f ms  (%zu Schläge)\n", name,
                            quantile(v, 0.5), quantile(v, 0.9), quantile(v, 1.0), v.size());
            };
            report("Schlagabweichung:", allDev);
            report("  mit Kick:", withKick);
            report("  ohne Kick:", noKick);
            // Ausreißer einzeln zeigen: sie verraten, an welcher Stelle die Phase springt
            int shown = 0;
            for (double t : predBeats) {
                if (t <= lockAt + 2.0) continue;
                const double d = nearestDist(truth.beats, t) * 1000.0;
                if (d > 40 && d <= 400 && shown < 20) {
                    std::printf("    Ausreißer bei %6.2f s: %.1f ms\n", t, d);
                    ++shown;
                }
            }
        }
    }

    // --- Grafikpuls: Haupttaktgeber mit und ohne Kick-Versatz --------------------
    // Nachbildung von KPLL in web/beat-visualizer.html, Logik Zeile fuer Zeile gleich.
    // Der Kick-Versatz ERSETZT den Haupttaktgeber nicht, er korrigiert ihn: die Kicks
    // sagen nur, um wieviel das Raster daneben liegt. Ein freilaufender Kick-Takt war
    // gemessen schlechter (Abschnitt 20).
    //
    // Zwei Referenzen, je nach Material:
    //   truth.beats - unabhaengig, aber nur fuer erzeugte Testsignale vorhanden.
    //   erkannte Kicks - fuer echte Musik das Einzige, was es gibt. Fuer den Abstand
    //   ist das wohlwollend (darauf rastet der Versatz ja ein); die aussagekraeftige
    //   Groesse ist dort der VERLAUF: wandert das Raster, oder steht es?
    if (!predBeats.empty() && !detKick.empty()) {
        // Periode am Zeitpunkt t: Median der Schlagabstaende in einem Fenster von
        // +-4 Schlaegen. Ein einzelner Abstand genuegt nicht, weil die Phasenregelung
        // ihn verzerrt.
        auto periodeBei = [&](double t) -> double {
            size_t i = 0;
            while (i + 1 < predBeats.size() && predBeats[i + 1] < t) ++i;
            std::vector<double> d;
            for (size_t j = (i > 4 ? i - 4 : 1); j < predBeats.size() && j <= i + 4; ++j)
                d.push_back(predBeats[j] - predBeats[j - 1]);
            if (d.empty()) return 0.5;
            std::sort(d.begin(), d.end());
            return d[d.size() / 2];
        };
        const double RASTER = kvRaster, HALT = 12.0;
        const size_t HN = static_cast<size_t>(kvN), HMIN = static_cast<size_t>(kvMin);
        double off = 0.0, kLast = -1e9;
        std::vector<double> hist;
        bool an = false;
        std::vector<double> devK, devH;                 // mit / ohne Kick-Versatz
        std::vector<std::pair<double, double>> vK, vH;   // Verlauf, Vorzeichen behalten
        size_t ik = 0, ip = 0;
        const std::vector<double>& ref = truth.valid ? truth.beats : detKick;
        while (ik < detKick.size() || ip < predBeats.size()) {
            const bool kickDran = ip >= predBeats.size() ||
                                  (ik < detKick.size() && detKick[ik] <= predBeats[ip]);
            if (kickDran) {
                const double k = detKick[ik++];
                const double P = periodeBei(k);
                // Raster des Haupttaktgebers an dieser Stelle
                const double r = nearest(predBeats, k);
                double e = k - r;
                e -= std::round(e / P) * P;
                if ((k - kLast) > HALT) { hist.clear(); off = 0.0; an = false; }
                kLast = k;
                // Nur Kicks, die schon nahe am Raster liegen, und daraus der Median:
                // gemessen liegen bei echter Musik nur 25-42 % der Kicks auf dem
                // Viertel, der Rest auf Achteln und Sechzehnteln.
                if (std::fabs(e) < P * RASTER) {
                    hist.push_back(e);
                    if (hist.size() > HN) hist.erase(hist.begin());
                    if (hist.size() >= HMIN) {
                        std::vector<double> m = hist;
                        std::sort(m.begin(), m.end());
                        const double med = m[m.size() / 2];
                        // Totzone: Ist der Median klein, korrigiert der Versatz nichts
                        // und traegt nur die Streuung der Kick-Erkennung bei. Gemessen
                        // am Demo-Beat (Kick exakt auf dem Raster) wanderte er dort um
                        // 9,1 ms - sichtbar als "laeuft davon und wird wieder synchron".
                        // Weiche Totzone (Soft-Threshold): der Betrag wird um kvTot
                        // verkleinert, nicht auf null geschaltet. Eine harte Schwelle
                        // wuerde bei einem Versatz um kvTot hin und her schalten und
                        // damit neue Unruhe erzeugen.
                        const double weich = med > 0 ? std::max(0.0, med - kvTot)
                                                     : std::min(0.0, med + kvTot);
                        off += (weich - off) * kvGain;
                        an = true;
                    }
                }
            } else {
                const double t = predBeats[ip++];
                if (t <= lockAt + 2.0) continue;
                if (an && (t - kLast) > HALT) { an = false; hist.clear(); off = 0.0; }
                const double raster = t + (an ? off : 0.0);
                double bK = 1e9, bH = 1e9;
                for (double b : ref) {
                    if (std::fabs(b - raster) < std::fabs(bK)) bK = raster - b;
                    if (std::fabs(b - t) < std::fabs(bH)) bH = t - b;
                }
                // Nur Schlaege werten, bei denen es ueberhaupt einen Bezugspunkt gibt
                if (std::fabs(bK) > 0.12 || std::fabs(bH) > 0.12) continue;
                devK.push_back(std::fabs(bK) * 1000.0);
                devH.push_back(std::fabs(bH) * 1000.0);
                vK.emplace_back(t, bK * 1000.0);
                vH.emplace_back(t, bH * 1000.0);
            }
        }
        if (!devK.empty()) {
            auto sprung = [](const std::vector<std::pair<double, double>>& v) {
                double vor = 1e9, mx = 0.0;
                if (v.empty()) return 0.0;
                for (double t0f = 0.0; t0f < v.back().first; t0f += 10.0) {
                    double su = 0.0; int c = 0;
                    for (const auto& pr : v)
                        if (pr.first >= t0f && pr.first < t0f + 10.0) { su += pr.second; ++c; }
                    if (!c) continue;
                    const double mw = su / c;
                    if (vor < 1e8) mx = std::max(mx, std::fabs(mw - vor));
                    vor = mw;
                }
                return mx;
            };
            std::printf("\n--- Grafikpuls: Kick-Versatz an oder aus ---\n");
            std::printf("Referenz: %s, %zu gewertete Schlaege\n",
                        truth.valid ? "echte Schlagzeiten (truth)" : "erkannte Kicks", devK.size());
            std::printf("%-22s Median %5.1f ms, 90 %% %5.1f ms, Maximum %6.1f ms, groesster Sprung %5.1f ms\n",
                        "ohne (nur Haupttakt):", quantile(devH, 0.5), quantile(devH, 0.9),
                        quantile(devH, 1.0), sprung(vH));
            std::printf("%-22s Median %5.1f ms, 90 %% %5.1f ms, Maximum %6.1f ms, groesster Sprung %5.1f ms\n",
                        "mit Kick-Versatz:", quantile(devK, 0.5), quantile(devK, 0.9),
                        quantile(devK, 1.0), sprung(vK));
            int weitH = 0, weitK = 0;
            for (size_t q = 0; q < devK.size(); ++q) {
                if (devH[q] > 30.0) ++weitH;
                if (devK[q] > 30.0) ++weitK;
            }
            std::printf("sichtbar verschoben (> 30 ms): ohne %.0f %%, mit %.0f %%\n",
                        100.0 * weitH / devK.size(), 100.0 * weitK / devK.size());

            // Wohin fallen die Kicks im Raster? Entscheidend fuer die Frage, ob eine
            // Mittelung ueberhaupt zulaessig ist: Liegen viele Kicks auf Achteln oder
            // Sechzehnteln, zieht ein Mittelwert das Raster zwischen zwei Lagen.
            int bin[16] = {0};
            int gesamt = 0;
            for (double kk : detKick) {
                if (kk <= lockAt + 2.0) continue;
                const double P = periodeBei(kk);
                const double r = nearest(predBeats, kk);
                double e = kk - r;
                e -= std::round(e / P) * P;
                int b2 = static_cast<int>(std::floor((e / P + 0.5) * 16.0));
                if (b2 < 0) b2 = 0;
                if (b2 > 15) b2 = 15;
                ++bin[b2];
                ++gesamt;
            }
            if (gesamt) {
                std::printf("Lage der %d Kicks im Schlagraster (-P/2 .. +P/2, je 1/16):\n  ", gesamt);
                for (int b2 = 0; b2 < 16; ++b2) std::printf("%4.0f", 100.0 * bin[b2] / gesamt);
                std::printf("  %%\n");
                std::printf("  auf dem Schlag (mittlere 1/8): %.0f %%\n",
                            100.0 * (bin[7] + bin[8]) / gesamt);
            }
        }
    }

    // --- Taktgeber gegen Kick: liegen die beiden Pulsquellen der Grafik zusammen? ---
    // Die Seite bildet ihren Puls als max(Taktgeber-Huellkurve, Kick-Huellkurve). Liegen
    // beide auseinander, sieht man zwei Pulse je Schlag oder einen verschmierten - genau
    // das Bild, das ein Nutzer als "verschoben" oder "nicht im Takt" beschreibt.
    if (!predBeats.empty() && !detKick.empty()) {
        std::vector<double> dt;
        std::vector<std::pair<double, double>> dtZeit;   // (Sekunde, Versatz in ms)
        for (double b : predBeats) {
            // nur Schlaege, auf denen ueberhaupt eine Kick liegt (sonst sagt der Abstand nichts)
            const double d = nearestDist(detKick, b);
            if (d <= 0.12) {
                // Vorzeichen: positiv = die Kick kommt NACH dem vorhergesagten Schlag
                double best = 1e9;
                for (double k : detKick)
                    if (std::fabs(k - b) < std::fabs(best)) best = k - b;
                dt.push_back(best * 1000.0);
                dtZeit.emplace_back(b, best * 1000.0);
            }
        }
        if (!dt.empty()) {
            std::vector<double> ab = dt;
            for (double& x : ab) x = std::fabs(x);
            std::sort(ab.begin(), ab.end());
            double m = 0.0;
            for (double x : dt) m += x;
            m /= static_cast<double>(dt.size());
            std::printf("\n--- Taktgeber gegen Kick (Pulsquellen der Grafik) ---\n");
            std::printf("Schlaege mit Kick:  %zu von %zu\n", dt.size(), predBeats.size());
            std::printf("Versatz:            Mittel %+.1f ms, Median %.1f ms, 90 %% %.1f ms, Maximum %.1f ms\n",
                        m, ab[ab.size() / 2], ab[static_cast<size_t>(ab.size() * 0.9)], ab.back());
            std::printf("                    (positiv = Kick nach dem vorhergesagten Schlag)\n");

            // --- Verlauf in 10-s-Fenstern ---
            // Die Kennzahlen darueber sagen nicht, OB der Versatz wandert. Ein Nutzer, der
            // "immer wieder synchron und dann auseinander" berichtet, beschreibt genau das:
            // der Taktgeber laeuft gegen die Musik weg und rastet wieder ein. Nur der
            // Verlauf zeigt das; ein Median ueber den ganzen Lauf verdeckt es.
            const double fen = 10.0;
            double ende = dtZeit.back().first;
            std::printf("Verlauf (10-s-Fenster, Mittel):\n ");
            int sp = 0;
            double vor = 1e9;
            double maxSchritt = 0.0;
            for (double t0 = 0.0; t0 < ende; t0 += fen) {
                double s = 0.0;
                int n = 0;
                for (const auto& p : dtZeit)
                    if (p.first >= t0 && p.first < t0 + fen) { s += p.second; ++n; }
                if (!n) continue;
                const double mw = s / n;
                if (vor < 1e8) maxSchritt = std::max(maxSchritt, std::fabs(mw - vor));
                vor = mw;
                std::printf(" %3.0fs:%+6.1f", t0, mw);
                if (++sp % 6 == 0) std::printf("\n ");
            }
            std::printf("\nGroesster Sprung zwischen zwei Fenstern: %.1f ms\n", maxSchritt);
            std::printf("  (unter ~15 ms sitzt der Puls stabil; darueber wandert der Taktgeber\n");
            std::printf("   gegen die Musik und ein vorhersagebasierter Puls wandert mit)\n");
        }
    }

    // --- Snare ohne Soll: zwei Groessen, die auch bei echter Musik etwas sagen ---
    // Die Testlieder haben keine Instrumenten-Sollzeitpunkte. Die Rate (Meldungen je
    // Schlag) und die Deckung mit den Kick-Meldungen zeigen trotzdem, ob die Trennung
    // greift: Eine Snare auf 2 und 4 ergibt die Rate 0,5; faellt eine Snare-Meldung
    // regelmaessig mit einer Kick zusammen, ist es vermutlich deren Leckage.
    if (!predBeats.empty()) {
        int gedeckt = 0;
        for (double t : detSnare)
            if (nearestDist(detKick, t) <= 0.035) ++gedeckt;
        const double rate = static_cast<double>(detSnare.size()) / static_cast<double>(predBeats.size());
        std::printf("\n--- Snare ohne Soll ---\n");
        std::printf("Meldungen:   %zu Snare, %zu Kick, %zu Schlaege\n",
                    detSnare.size(), detKick.size(), predBeats.size());
        std::printf("Rate:        %.2f Snare-Meldungen je Schlag (0,5 = Snare auf 2 und 4)\n", rate);
        std::printf("Deckung:     %.0f %% der Snare-Meldungen liegen auf einer Kick-Meldung\n",
                    detSnare.empty() ? 0.0 : 100.0 * gedeckt / static_cast<double>(detSnare.size()));

        // Quantile der beiden Verhaeltnisse, getrennt nach Kick-Deckung. Unterscheiden
        // sich die Gruppen nicht, kann keine Schwelle auf diesen Groessen helfen.
        if (!bandLog.empty() && !detSnare.empty()) {
            auto bandBei = [&](double t) -> const BandRow* {
                const BandRow* best = nullptr;
                double bd = 1e9;
                for (const auto& r : bandLog) {
                    const double d = std::fabs(r.t - t);
                    if (d < bd) { bd = d; best = &r; }
                }
                return best;
            };
            std::vector<double> koMit, koOhne, shMit, shOhne;
            for (double t : detSnare) {
                const BandRow* r = bandBei(t);
                if (!r) continue;
                const double ko = r->snare > 1e-9 ? r->body / r->snare : 0.0;
                const double sh = r->hat > 1e-9 ? r->snare / r->hat : 0.0;
                if (nearestDist(detKick, t) <= 0.035) { koMit.push_back(ko); shMit.push_back(sh); }
                else { koOhne.push_back(ko); shOhne.push_back(sh); }
            }
            auto q = [](std::vector<double>& v, double p) {
                if (v.empty()) return 0.0;
                std::sort(v.begin(), v.end());
                const size_t i = std::min(v.size() - 1,
                                          static_cast<size_t>(p * static_cast<double>(v.size() - 1) + 0.5));
                return v[i];
            };
            std::printf("Verteilung (Quantile 10/50/90 %%):\n");
            std::printf("  Koerper/Snare  auf einer Kick (%zu): %.2f / %.2f / %.2f\n",
                        koMit.size(), q(koMit, 0.1), q(koMit, 0.5), q(koMit, 0.9));
            std::printf("                 sonst          (%zu): %.2f / %.2f / %.2f\n",
                        koOhne.size(), q(koOhne, 0.1), q(koOhne, 0.5), q(koOhne, 0.9));
            // Abstaende aufeinanderfolgender Meldungen, in Schlagdauern: zeigt, ob eine
            // taktgekoppelte Sperrzeit ueberhaupt etwas zu tun haette.
            if (detSnare.size() > 1 && predBeats.size() > 1) {
                double pSum = 0.0;
                for (size_t i = 1; i < predBeats.size(); ++i) pSum += predBeats[i] - predBeats[i - 1];
                const double per = pSum / static_cast<double>(predBeats.size() - 1);
                int u16 = 0, u8 = 0, u4 = 0, u2 = 0, rest = 0;
                for (size_t i = 1; i < detSnare.size(); ++i) {
                    const double d = (detSnare[i] - detSnare[i - 1]) / per;
                    if (d < 0.1875) ++u16;        // unter einer Sechzehntel
                    else if (d < 0.375) ++u8;     // Sechzehntel bis Achtel
                    else if (d < 0.75) ++u4;      // Achtel bis Viertel
                    else if (d < 1.5) ++u2;       // etwa ein Schlag
                    else ++rest;
                }
                std::printf("Abstaende (Schlagdauer %.0f ms): <1/16: %d, 1/16-1/8: %d, "
                            "1/8-1/4: %d, ~1 Schlag: %d, groesser: %d\n",
                            per * 1000.0, u16, u8, u4, u2, rest);
            }
            std::printf("  Snare/Hi-Hat   auf einer Kick (%zu): %.2f / %.2f / %.2f\n",
                        shMit.size(), q(shMit, 0.1), q(shMit, 0.5), q(shMit, 0.9));
            std::printf("                 sonst          (%zu): %.2f / %.2f / %.2f\n",
                        shOhne.size(), q(shOhne, 0.1), q(shOhne, 0.5), q(shOhne, 0.9));
        }
    }

    if (truth.valid) {
        std::printf("\n--- Instrumente (Toleranz 35 ms) ---\n");
        const Match mk = matchEvents(detKick, truth.kicks, 35);
        const Match ms = matchEvents(detSnare, truth.claps, 35);
        const Match mh = matchEvents(detHat, truth.hats, 35);
        std::printf("Kick:      %3.0f %% erkannt / %3.0f %% richtig  (%d erkannt, %d echte)\n", mk.recall, mk.precision,
                    mk.detected, mk.truthCount);
        std::printf("Snare:     %3.0f %% erkannt / %3.0f %% richtig  (%d erkannt, %d echte)\n", ms.recall, ms.precision,
                    ms.detected, ms.truthCount);
        std::printf("Hi-Hat:    %3.0f %% erkannt / %3.0f %% richtig  (%d erkannt, %d echte)\n", mh.recall, mh.precision,
                    mh.detected, mh.truthCount);

        // Wo liegen die Snare-Fehlmeldungen? Ohne diese Frage zu beantworten, waere jedes
        // Gegenmittel geraten. Zugeordnet wird nach dem naechsten echten Ereignis.
        if (!truth.claps.empty()) {
            int naheHat = 0, naheKick = 0, naheBeides = 0, nichts = 0;
            double sumVerh = 0.0, sumKoerper = 0.0;   // bei den Fehlmeldungen
            double sumVerhOk = 0.0, sumKoerperOk = 0.0;  // bei den richtigen
            int nFalsch = 0, nRichtig = 0;
            auto bandBei = [&](double t) {
                // Frame, dessen Mitte am naechsten liegt
                const BandRow* best = nullptr;
                double bd = 1e9;
                for (const auto& r : bandLog) {
                    const double d = std::fabs(r.t - t);
                    if (d < bd) { bd = d; best = &r; }
                }
                return best;
            };
            for (double t : detSnare) {
                const bool istRichtig = nearestDist(truth.claps, t) <= 0.035;
                const BandRow* r = bandBei(t);
                const double verh = (r && r->hat > 1e-9) ? r->snare / r->hat : 0.0;
                const double koerper = (r && r->snare > 1e-9) ? r->body / r->snare : 0.0;
                if (istRichtig) {
                    ++nRichtig; sumVerhOk += verh; sumKoerperOk += koerper;
                    continue;
                }
                ++nFalsch; sumVerh += verh; sumKoerper += koerper;
                const bool h = nearestDist(truth.hats, t) <= 0.035;
                const bool k = nearestDist(truth.kicks, t) <= 0.035;
                if (h && k) ++naheBeides; else if (h) ++naheHat; else if (k) ++naheKick; else ++nichts;
            }
            std::printf("\n--- Snare-Fehlmeldungen (%d von %d) ---\n", nFalsch, ms.detected);
            if (nFalsch > 0) {
                std::printf("  auf einer Hi-Hat:        %d\n", naheHat);
                std::printf("  auf einer Kick:          %d\n", naheKick);
                std::printf("  auf Hi-Hat UND Kick:     %d\n", naheBeides);
                std::printf("  bei keinem Ereignis:     %d\n", nichts);
                std::printf("  Snare/Hi-Hat-Band:  %.2f im Mittel (bei den richtigen %.2f)\n",
                            sumVerh / nFalsch, nRichtig ? sumVerhOk / nRichtig : 0.0);
                std::printf("  Koerper/Snare-Band: %.3f im Mittel (bei den richtigen %.3f)\n",
                            sumKoerper / nFalsch, nRichtig ? sumKoerperOk / nRichtig : 0.0);
                std::printf("  (Schwellen: Snare/Hi-Hat > %.2f, Koerper/Snare < %.2f%s)\n",
                            an.instruments().snareHatRatio(), an.instruments().snareBodyMax(),
                            an.instruments().snareBodyMax() <= 0.0 ? " = aus" : "");
            }
            if (snareDiag) {
                std::printf("\n--- jede Snare-Meldung einzeln ---\n");
                std::printf("      Zeit  richtig  Snare-Band  Hi-Hat-Band  Koerper   S/H  Koerper/S\n");
                for (double t : detSnare) {
                    const bool ok = nearestDist(truth.claps, t) <= 0.035;
                    const BandRow* r = bandBei(t);
                    if (!r) continue;
                    std::printf("  %8.3f  %-7s  %10.4f  %11.4f  %7.4f  %4.2f  %9.3f\n",
                                t, ok ? "ja" : "NEIN", r->snare, r->hat, r->body,
                                r->hat > 1e-9 ? r->snare / r->hat : 0.0,
                                r->snare > 1e-9 ? r->body / r->snare : 0.0);
                }
            }
        }

        std::printf("\n--- Abschnitte ---\n");
        // Berechtigte Auslöser sind Abschnittsgrenzen UND Breaks/Drops (Kick-Pausen),
        // weil die Erkennung genau auf solche Änderungen des Klangbildes anspricht.
        std::vector<double> allCh = truth.sections;
        allCh.insert(allCh.end(), truth.changes.begin(), truth.changes.end());
        std::sort(allCh.begin(), allCh.end());
        allCh.erase(std::unique(allCh.begin(), allCh.end(),
                                [](double a, double b) { return std::fabs(a - b) < 0.1; }),
                    allCh.end());
        std::printf("%zu Strukturwechsel im Signal (%zu Abschnittsgrenzen, %zu Breaks/Drops), %zu erkannt\n",
                    allCh.size(), truth.sections.size(), truth.changes.size(), detSections.size());
        int found = 0, blind = 0, missed = 0;
        for (double t : allCh) {
            if (t < 10.0) {
                std::printf("  Wechsel bei %6.2f s: vor dem Einschwingen der Vergleichsbasis (9,5 s)\n", t);
                continue;
            }
            double best = 1e9;
            for (double d : detSections)
                if (d >= t - 0.5 && d <= t + 2.5) best = std::min(best, d - t);
            if (best < 1e8) {
                std::printf("  Wechsel bei %6.2f s: erkannt %+.2f s danach\n", t, best);
                ++found;
                continue;
            }
            // Nach jeder Erkennung ist die Vergleichsbasis auf 1,5 s gekürzt und braucht
            // 8 s, bis sie wieder voll ist: in diesem Fenster kann nichts erkannt werden.
            double prev = -1e9;
            for (double d : detSections)
                if (d < t) prev = std::max(prev, d);
            if (t - prev < 8.0) {
                std::printf("  Wechsel bei %6.2f s: im Blindfenster nach der Erkennung bei %.2f s\n", t, prev);
                ++blind;
            } else {
                std::printf("  Wechsel bei %6.2f s: nicht erkannt\n", t);
                ++missed;
            }
        }
        size_t falsePos = 0;
        for (double d : detSections) {
            bool near = false;
            for (double t : allCh)
                if (d >= t - 0.5 && d <= t + 2.5) near = true;
            if (!near) {
                ++falsePos;
                std::printf("  Fehlauslöser bei %6.2f s\n", d);
            }
        }
        std::printf("Ergebnis:           %d erkannt, %d im Blindfenster, %d verpasst, %zu Fehlauslöser\n", found, blind,
                    missed, falsePos);
        std::printf("erkannt bei:       ");
        for (double d : detSections) std::printf(" %.2f", d);
        std::printf(" s\n");
        // Verlauf des Abstandsmaßes um die echten Wechsel herum (Schwelle 2,6 - 1,6*Empfindlichkeit)
        for (double t : truth.sections) {
            if (t < 10.0) continue;
            std::printf("  Abstandsmaß um %6.2f s:", t);
            for (const auto& p : novLog)
                if (p.first / 1000.0 >= t - 0.6 && p.first / 1000.0 <= t + 2.2) std::printf(" %.2f", p.second);
            std::printf("\n");
        }
        double novMax = 0;
        for (const auto& p : novLog) novMax = std::max(novMax, p.second);
        std::printf("  Höchstwert im ganzen Stück: %.2f\n", novMax);
    } else if (!detSections.empty()) {
        std::printf("\n--- Abschnitte ---\n%zu Wechsel erkannt bei:", detSections.size());
        for (double d : detSections) std::printf(" %.1f", d);
        std::printf(" s\n");
    }

    std::printf("\n--- Tonart ---\n");
    for (const auto& kc : keyChanges)
        std::printf("  %6.2f s: %s\n", kc.first, bb::KeyDetector::name(kc.second).c_str());
    const int finalKey = keyChanges.empty() ? -1 : keyChanges.back().second;
    std::printf("Ergebnis:           %s", bb::KeyDetector::name(finalKey).c_str());
    if (truth.valid && truth.keyIndex >= 0)
        std::printf("   (Soll %s – %s)", bb::KeyDetector::name(truth.keyIndex).c_str(),
                    finalKey == truth.keyIndex ? "richtig" : "falsch");
    std::printf("\nKorrelation:        %.2f, Bass-Anteil des Grundtons %.2f\n", an.key().correlation(),
                an.key().bassShare());
    {
        // Akkordfolge: zeigt, worauf das Kadenz-Kriterium sich stuetzt
        const auto& cl = an.key().chords();
        if (!cl.empty()) {
            std::printf("Akkorde:            %d Wechsel, zuletzt %s\n", static_cast<int>(cl.size()),
                        bb::KeyDetector::chordName(cl.back().second).c_str());
            // Gesamtdauer je Akkord: Die Tonika sollte laenger gehalten werden als die
            // Subdominante - daran entscheidet sich, ob die Dauer ueberhaupt als
            // Kriterium taugt.
            {
                double dauer[24] = {0.0};
                for (size_t i2 = 0; i2 + 1 < cl.size(); ++i2) {
                    const int ch = cl[i2].second;
                    if (ch >= 0 && ch < 24) dauer[ch] += cl[i2 + 1].first - cl[i2].first;
                }
                int idx[24];
                for (int i2 = 0; i2 < 24; ++i2) idx[i2] = i2;
                std::sort(idx, idx + 24, [&](int a2, int b2) { return dauer[a2] > dauer[b2]; });
                double gesamt = 0.0;
                for (int i2 = 0; i2 < 24; ++i2) gesamt += dauer[i2];
                std::printf("  Dauer je Akkord: ");
                for (int i2 = 0; i2 < 6 && dauer[idx[i2]] > 0.0; ++i2)
                    std::printf("%s %.0f s (%.0f %%)  ", bb::KeyDetector::chordName(idx[i2]).c_str(),
                                dauer[idx[i2]], 100.0 * dauer[idx[i2]] / (gesamt + 1e-9));
                std::printf("\n");
            }
            std::printf("  Folge:           ");
            const size_t von = cl.size() > 24 ? cl.size() - 24 : 0;
            for (size_t i2 = von; i2 < cl.size(); ++i2)
                std::printf("%s ", bb::KeyDetector::chordName(cl[i2].second).c_str());
            std::printf("\n");
        }
    }
    std::printf("Stimmung:           %+.0f Cent gegen a' = 440 Hz (Einigkeit %.2f%s)\n",
                an.tuningCents(), an.tuningConcentration(),
                an.tuningConcentration() >= 0.5 ? "" : ", zu gering - keine Korrektur");

    if (verbose) {
        std::printf("\n--- Phasenregelung (Fehler in ms, Zweig 0=klein 1=abgewartet 2=übernommen) ---\n");
        const char* zw[3] = {"klein", "abgewartet", "ÜBERNOMMEN"};
        for (const auto& p : phaseLog) {
            const double t = std::get<0>(p);
            if (t < 14.0 || t > 26.0) continue;
            std::printf("  %6.2f s: %+7.1f ms  %s\n", t, std::get<1>(p), zw[std::get<2>(p)]);
        }
    }

    std::printf("\n--- Ausgabe an den Deluge (Sicherheit 80 %% oder 20 s Fuehrung) ---\n");
    if (sends.empty())
        std::printf("  nichts gesendet - die Sicherheit des Grundtons blieb unter 80 %%\n");
    for (const auto& sd : sends)
        std::printf("  %6.2f s: %-8s -> Grundton %-3s (%.0f %% sicher)\n", std::get<0>(sd),
                    bb::KeyDetector::name(std::get<1>(sd)).c_str(),
                    bb::KeyDetector::rootName(std::get<2>(sd)).c_str(), 100.0 * std::get<3>(sd));

    std::printf("\n--- Sicherheit im Verlauf (alle 5 s) ---\n");
    std::printf("    Zeit  Tonart     Tonart Grundton | Korrelation Abstand AbstandGrundton Fuehrung\n");
    for (const auto& k : keyTrace)
        std::printf("  %6.2f s: %-8s %5.0f %% %5.0f %%   | %8.3f %+8.3f %+8.3f %7.1f s\n", std::get<0>(k),
                    bb::KeyDetector::name(std::get<1>(k)).c_str(), 100.0 * std::get<2>(k),
                    100.0 * std::get<4>(k), std::get<6>(k), std::get<3>(k), std::get<5>(k),
                    std::get<7>(k));

    // Woran die Tonart haengt: die zwoelf Tonhaeufigkeiten und die besten Bewertungen.
    // Fehlt etwa die grosse Terz, ist hier zu sehen, dass ihr Platz leer bleibt.
    {
        const char* tn[12] = {"C", "Cis", "D", "Es", "E", "F", "Fis", "G", "As", "A", "B", "H"};
        const auto& p = an.key().profile();
        std::printf("\n--- Tonhaeufigkeiten am Ende (Prozent) ---\n");
        for (int k2 = 0; k2 < 12; ++k2) std::printf("%5s", tn[k2]);
        std::printf("\n");
        for (int k2 = 0; k2 < 12; ++k2) std::printf("%5.1f", 100.0 * p[static_cast<size_t>(k2)]);
        std::printf("\n\n--- Beste Tonarten am Ende ---\n");
        const auto& sc = an.key().scores();
        std::vector<std::pair<double, int>> rang;
        for (int k2 = 0; k2 < 24; ++k2) rang.emplace_back(sc[static_cast<size_t>(k2)], k2);
        std::sort(rang.rbegin(), rang.rend());
        for (int k2 = 0; k2 < 5; ++k2)
            std::printf("  %-10s %.3f\n", bb::KeyDetector::name(rang[static_cast<size_t>(k2)].second).c_str(),
                        rang[static_cast<size_t>(k2)].first);
    }

    std::printf("\n--- Tempo-Schätzungen des Trackers (erste 12) ---\n");
    for (size_t i = 0; i < tempoLog.size() && i < 12; ++i)
        std::printf("  %6.2f s: %.2f BPM\n", tempoLog[i].first, tempoLog[i].second);
    std::printf("insgesamt %zu Schätzungen\n", tempoLog.size());

    // Verlauf alle 5 s: Nur daran ist zu sehen, WANN das Tempo auf ein Vielfaches
    // springt und ob es dort bleibt. Mit dem Soll daneben steht auch gleich da, um
    // welchen Faktor es danebenliegt.
    if (!tempoLog.empty()) {
        std::printf("\n--- Tempo im Verlauf (alle 5 s) ---\n");
        double next = 0.0;
        for (size_t i = 0; i < tempoLog.size(); ++i) {
            if (tempoLog[i].first < next) continue;
            next = tempoLog[i].first + 5.0;
            const double b = tempoLog[i].second;
            char faktor[32] = "";
            if (sollBpm > 0) {
                const double f = b / sollBpm;
                const double kand[6] = {0.5, 2.0 / 3.0, 1.0, 4.0 / 3.0, 1.5, 2.0};
                const char* nam[6] = {"halb", "2/3", "SOLL", "4/3", "1,5x", "doppelt"};
                for (int k2 = 0; k2 < 6; ++k2)
                    if (std::fabs(f - kand[k2]) < 0.04) std::snprintf(faktor, sizeof faktor, " %s", nam[k2]);
            }
            std::printf("  %6.1f s: %6.2f BPM%s\n", tempoLog[i].first, b, faktor);
        }
    }
    return 0;
}
