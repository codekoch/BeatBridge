#include "dsp/key_detector.h"

#include <algorithm>
#include <cmath>

namespace bb {

namespace {
// Profile nach David Temperley
// Profil 0: nach David Temperley, aus einem Korpus europaeischer Kunstmusik gewonnen.
const double kMaj[12] = {5, 2, 3.5, 2, 4.5, 4, 2, 4.5, 2, 3.5, 1.5, 4};
const double kMin[12] = {5, 2, 3.5, 4.5, 2, 4, 2, 4.5, 3.5, 2, 1.5, 4};

// Profil 1: aus dem Projekt ifeelvoid/keyfinder (Datei KeyDetector.swift, Stil "edm"),
// dort aus den GiantSteps+-Annotationen gefittet.
//
// HERKUNFT UND LIZENZ: Der Code jenes Projekts steht unter MIT, die Profilwerte sind
// laut seiner CREDITS.txt aber aus CC-BY-SA-4.0-Daten abgeleitet und werden "offered
// under the same terms". Fuer den privaten Gebrauch auf eigenen Rechnern spielt das
// keine Rolle (ShareAlike greift erst bei Weitergabe an Dritte) - der Nutzer hat das am
// 1.12.2026 so entschieden. DESHALB IST DIESES PROFIL NICHT DER STANDARD: Wird die exe
// doch einmal weitergegeben, genuegt es, [analyse] tonartprofil wieder auf 0 zu stellen,
// und es sind keine fremden Daten mehr enthalten.
//
// Der auffaellige Unterschied ist die FLACHHEIT: Bei Temperley steht der Grundton zur
// schwaechsten Stufe wie 5 zu 1,5, hier nur wie 0,128 zu 0,062.
const double kMaj2[12] = {0.12759301, 0.06232812, 0.08561400, 0.06243445, 0.10059235, 0.08946811,
                          0.06685371, 0.11450725, 0.06293247, 0.08759938, 0.06163203, 0.07844513};
const double kMin2[12] = {0.12295832, 0.06713258, 0.08267739, 0.10456109, 0.06793501, 0.08110915,
                          0.06509664, 0.10267884, 0.08369819, 0.06756750, 0.08065857, 0.07392674};
const char* kNamesMaj[12] = {"C", "Des", "D", "Es", "E", "F", "Fis", "G", "As", "A", "B", "H"};
const char* kNamesMin[12] = {"c", "cis", "d", "dis", "e", "f", "fis", "g", "gis", "a", "b", "h"};
const char* kRoot[12] = {"C", "Cis", "D", "Es", "E", "F", "Fis", "G", "As", "A", "B", "H"};
// Schritte (je 500 ms), die eine knapp bessere Tonart durchhalten muss: 240 = 2 Minuten
constexpr int kLangSchritte = 120;

// Nach so vielen Sekunden ununterbrochener Fuehrung gilt eine Tonart allein deshalb als
// sicher. An zehn Liedern gemessen, siehe docs/stufe1_messwerte.md, Abschnitt 11.
//
// Der Wert haengt daran, was wichtiger ist. Gemessen man den Anteil der ZEIT, in der eine
// falsche Note anliegt, waeren 120 s richtig (4,4 % Fehlanteil gegen 12 % bei 20 s).
// Der Nutzer hat aber entschieden: "moeglichst schnell senden und sich zur Not nochmal
// aendern" - und nach dieser Messgroesse ist 20 s in jeder Hinsicht besser:
//
//   120 s:  8 von 10 Liedern senden ueberhaupt, Median 70 s bis zur ersten Note
//    20 s: 10 von 10 Liedern senden,            Median 35 s, oefter gleich richtig
//
// Bei 120 s bleiben zwei Lieder stumm, deshalb ist dort auch der am Ende anliegende Ton
// seltener richtig. Der Preis sind zwei Korrekturen auf zehn Lieder: Bei "Assez" liegt
// zuerst G an und wird nach gut 80 s auf E berichtigt. Kuerzer als 20 s (15 s probiert)
// trifft seltener gleich richtig und korrigiert dafuer dreimal.
constexpr double kHoldSec = 120.0;
}  // namespace

void KeyDetector::reset() {
    ch_.fill(0.0);
    bass_.fill(0.0);
    cumCh_.fill(0.0);
    cumBass_.fill(0.0);
    cumN_ = 0;
    cumNb_ = 0;
    quiet_ = 0;
    n_ = 0;
    cur_ = -1;
    cand_ = -1;
    candN_ = 0;
    langCand_ = -1;
    langN_ = 0;
    raw_ = -1;
    corr_ = 0.0;
    rel_ = 0.0;
    t_ = -1e9;
    rootHold_ = 0.0;
    chWin_.fill(0.0);
    trans_.fill(0.0f);
    chordLog_.clear();
    chordCand_ = chordCur_ = -1;
    chordHold_ = 0;
    transN_ = 0.0;
    dauer_.fill(0.0);
    dauerN_ = 0.0;
    chordSeit_ = 0.0;
    conf_ = 0.0;
    margin_ = 0.0;
    rootConf_ = 0.0;
    rootMargin_ = 0.0;
    curCorr_ = 0.0;
}

std::string KeyDetector::name(int k) {
    if (k < 0) return "–";
    if (k < 12) return std::string(kNamesMaj[k]) + "-Dur";
    return std::string(kNamesMin[k - 12]) + "-Moll";
}

std::string KeyDetector::rootName(int pc) { return kRoot[((pc % 12) + 12) % 12]; }

double KeyDetector::pearson(const std::array<double, 12>& x, const double* p, int r) {
    double mx = 0.0, mp = 0.0;
    for (int i = 0; i < 12; ++i) {
        mx += x[static_cast<size_t>(i)];
        mp += p[i];
    }
    mx /= 12.0;
    mp /= 12.0;
    double sxy = 0.0, sxx = 0.0, spp = 0.0;
    for (int i = 0; i < 12; ++i) {
        const double a = x[static_cast<size_t>((i + r) % 12)] - mx;
        const double b = p[i] - mp;
        sxy += a * b;
        sxx += a * a;
        spp += b * b;
    }
    return sxy / std::sqrt(sxx * spp + 1e-12);
}

int KeyDetector::bestChord(const std::array<double, 12>& v) const {
    double sum = 1e-9;
    for (int i = 0; i < 12; ++i) sum += v[static_cast<size_t>(i)];
    int best = -1;
    double bs2 = -1e9;
    for (int k = 0; k < 24; ++k) {
        const int r = k % 12, t = (k < 12) ? 4 : 3;   // grosse oder kleine Terz
        const double in = v[static_cast<size_t>(r)] + v[static_cast<size_t>((r + t) % 12)] +
                          v[static_cast<size_t>((r + 7) % 12)];
        // Anteil der drei Akkordtoene, abzueglich dessen, was drei beliebige Toene schon
        // zufaellig haetten (3/12). So gewinnt nur ein Dreiklang, der wirklich heraussticht.
        const double sc = in / sum - 0.25;
        if (sc > bs2) {
            bs2 = sc;
            best = k;
        }
    }
    return bs2 > 0.08 ? best : -1;   // zu flach: kein klarer Akkord
}

// Wie gut die gezaehlten Akkordwechsel zu dieser Tonart passen.
//
// Gezaehlt werden die Kadenzschritte, die die Tonika ausweisen: V -> I (authentisch),
// IV -> I (plagal) und I -> V (Halbschluss). Die Dominante ist in Dur UND Moll meist ein
// Dur-Akkord (harmonisches Moll), deshalb wird sie hier immer als Dur gesucht.
double KeyDetector::kadenz(int k) const {
    if (transN_ < 4.0) return 0.0;
    const int r = k % 12;
    const bool moll = k >= 12;
    const int I = moll ? 12 + r : r;
    const int V = (r + 7) % 12;                       // Dur-Dreiklang auf der Quinte
    const int IV = moll ? 12 + (r + 5) % 12 : (r + 5) % 12;
    const auto tr = [this](int a, int b) { return static_cast<double>(trans_[static_cast<size_t>(a * 24 + b)]); };
    double sc = 2.0 * tr(V, I) + 1.0 * tr(IV, I) + 0.5 * tr(I, V);
    sc /= transN_;   // Anteil, nicht Anzahl: sonst entscheidet die Laenge des Stuecks
    // Der zuletzt gehaltene Akkord ist das staerkste einzelne Zeichen fuer die Tonika.
    // Er wird nach der Normierung addiert, sonst verschwindet er bei einem langen Stueck
    // (bei 179 Uebergaengen waere er auf ein Hundertstel geschrumpft).
    if (!chordLog_.empty() && chordLog_.back().second == I) sc += 0.15;
    return sc;
}

// Anteil der Zeit, in der ein Akkord auf dem Grundton dieser Tonart steht.
//
// Die Tonika wird laenger gehalten als die Subdominante - das ist die Information, die
// in der blossen Tonhaeufigkeit nicht steckt. Bei "You Ain't Seen Nothing Yet" steht die
// Haeufigkeit 13,1 % (D) gegen 11,6 % (A) und zeigt damit auf die falsche Tonart; die
// Akkorddauer steht 38 % (A) gegen 22 % (D) und zeigt richtig.
double KeyDetector::akkordDauer(int k) const {
    if (dauerN_ < 20.0) return 0.0;   // unter ca. 20 s Akkordmaterial nicht aussagekraeftig
    return dauer_[static_cast<size_t>(k % 12)] / dauerN_;
}

bool KeyDetector::sample(double tMs, const std::array<float, 12>& c, const std::array<float, 12>& bs) {
    double s = 0.0;
    for (int i = 0; i < 12; ++i) s += c[static_cast<size_t>(i)];
    // Pause (> 2 s ohne Töne): neues Lied wahrscheinlich -> Mittelwerte zurücksetzen
    if (s < 1e-4) {
        if (++quiet_ > 23) {
            // Pause (> 2 s): wahrscheinlich ein neues Lied – beide Mittelungsstufen
            // zurücksetzen, sonst zieht das alte Lied die neue Tonart mit
            ch_.fill(0.0);
            bass_.fill(0.0);
            cumCh_.fill(0.0);
            cumBass_.fill(0.0);
            cumN_ = 0;
            cumNb_ = 0;
            n_ = 0;
            candN_ = 0;
            conf_ = 0.0;
            rootConf_ = 0.0;
        }
        return false;
    }
    quiet_ = 0;
    // Stufe 1: schnelle EMA über ca. 15 s; am Anfang schneller, bis genug Daten da sind
    const double al = std::max(0.006, 1.0 / (n_ + 1.0));
    for (int i = 0; i < 12; ++i) {
        const double v = c[static_cast<size_t>(i)] / s;
        ch_[static_cast<size_t>(i)] += (v - ch_[static_cast<size_t>(i)]) * al;
        cumCh_[static_cast<size_t>(i)] += v;  // Stufe 2: Gesamtmittel seit Liedbeginn
    }
    cumN_ += 1.0;
    double sb = 0.0;
    for (int i = 0; i < 12; ++i) sb += bs[static_cast<size_t>(i)];
    if (sb > 1e-4) {
        for (int i = 0; i < 12; ++i) {
            const double v = bs[static_cast<size_t>(i)] / sb;
            bass_[static_cast<size_t>(i)] += (v - bass_[static_cast<size_t>(i)]) * al;
            cumBass_[static_cast<size_t>(i)] += v;
        }
        cumNb_ += 1.0;
    }
    // Akkordverfolgung: ueber ca. 0,4 s mitteln, dann den besten Dreiklang suchen.
    // Ein Wechsel zaehlt erst, wenn der neue Akkord dreimal in Folge fuehrt - sonst
    // zaehlt jedes Durchgangs-Chroma als eigener Akkord.
    if (kadW_ > 0.0 || chordTrack_) {
        constexpr double alc = 0.22;   // ca. 0,4 s bei 93 ms je Frame
        for (int i = 0; i < 12; ++i)
            chWin_[static_cast<size_t>(i)] +=
                (c[static_cast<size_t>(i)] - chWin_[static_cast<size_t>(i)]) * alc;
        const int ch = bestChord(chWin_);
        if (ch >= 0) {
            if (ch == chordCand_) {
                ++chordHold_;
            } else {
                chordCand_ = ch;
                chordHold_ = 1;
            }
            if (chordHold_ == 3 && ch != chordCur_) {
                if (chordCur_ >= 0) {
                    trans_[static_cast<size_t>(chordCur_ * 24 + ch)] += 1.0f;
                    transN_ += 1.0;
                    // Haltedauer des abgeloesten Akkords, auf seinen GRUNDTON gebucht.
                    // Nicht auf den genauen Dreiklang: Ob er Dur oder Moll war, ist bei
                    // bluesiger Begleitung unsicher (gemessen an "You Ain't Seen Nothing
                    // Yet": A-Dur und a-Moll teilen sich dort die Zeit), der Grundton
                    // dagegen steht fest.
                    const double halt = (tMs - chordSeit_) * 0.001;
                    if (halt > 0.0 && halt < 60.0) {
                        dauer_[static_cast<size_t>(chordCur_ % 12)] += halt;
                        dauerN_ += halt;
                    }
                }
                chordSeit_ = tMs;
                chordCur_ = ch;
                if (chordLog_.size() < 4000) chordLog_.emplace_back(tMs / 1000.0, ch);
            }
        }
    }
    ++n_;
    if (n_ < 60) {
        // Zu wenig Daten für eine Bewertung: Sicherheit wächst erst mit der Mittelung
        conf_ = std::min(conf_, n_ / 160.0);
        rootConf_ = std::min(rootConf_, n_ / 160.0);
        return false;
    }
    if (tMs - t_ < 500.0) return false;
    // Abstand zum vorigen Bewertungsschritt (fuer die Fuehrungsdauer unten). Beim
    // ersten Schritt ist t_ noch -1e9, dann zaehlt ein Schritt als 0,5 s.
    dtSec_ = (t_ < 0.0) ? 0.5 : std::min(5.0, (tMs - t_) * 0.001);
    t_ = tMs;

    // Entscheidungsprofil: halb schnelle EMA, halb Gesamtmittel seit Liedbeginn.
    // Dadurch wird die Erkennung im Verlauf eines Liedes immer stabiler, reagiert
    // am Anfang aber trotzdem zügig (Verfahren aus Audio2Midi).
    std::array<double, 12> prof{}, bprof{};
    for (int i = 0; i < 12; ++i) {
        prof[static_cast<size_t>(i)] =
            cumN_ > 0 ? 0.5 * ch_[static_cast<size_t>(i)] + 0.5 * (cumCh_[static_cast<size_t>(i)] / cumN_)
                      : ch_[static_cast<size_t>(i)];
        bprof[static_cast<size_t>(i)] =
            cumNb_ > 0 ? 0.5 * bass_[static_cast<size_t>(i)] + 0.5 * (cumBass_[static_cast<size_t>(i)] / cumNb_)
                       : bass_[static_cast<size_t>(i)];
    }

    // Bewertung = Korrelation mit dem Temperley-Profil + 1,5 x Anteil des Grundtons im Bass.
    // Der Bonus trennt Tonarten mit gleichem Tonvorrat (d-Moll / F-Dur).
    double best = -9.0, cur = -9.0, bestCorr = 0.0, rawBest = -2.0, curCorr = 0.0;
    double bestOther = -9.0;      // beste Bewertung außer der angezeigten Tonart
    double bestOtherRoot = -9.0;  // dasselbe, aber nur Tonarten mit anderem Grundton
    int bk = -1;
    // Grundton, den die Deluge-Ausgabe für eine Tonart senden würde
    const auto sendPc = [this](int k) {
        const int r = k % 12;
        return (k >= 12 && relMajor_) ? (r + 3) % 12 : r;
    };
    const int curPc = cur_ >= 0 ? sendPc(cur_) : -1;
    raw_ = -1;
    for (int k = 0; k < 24; ++k) {
        // Profil, bei Bedarf mit verschobener Gewichtung von Grundton und Quinte.
        //
        // Anlass: Fast alle Fehlerkennungen an den Testliedern sind Quintfehler - es
        // gewinnt die Dominante oder Subdominante statt der Tonika. Im Temperley-Profil
        // ist die Quinte (4,5) fast so stark wie der Grundton (5,0), ein Stueck mit viel
        // Quinte passt deshalb auch gut zum Profil seiner Dominante.
        double pm[12];
        const double* basis = profil_ == 1 ? (k < 12 ? kMaj2 : kMin2) : (k < 12 ? kMaj : kMin);
        for (int i = 0; i < 12; ++i) pm[i] = basis[i];
        pm[0] *= grundGew_;   // Grundton
        pm[7] *= quintGew_;   // Quinte
        const double co = pearson(prof, pm, k % 12);
        // Terz-Kriterium: Verhältnis von großer zu kleiner Terz über dem Grundton,
        // auf -1..+1 normiert. Für eine Dur-Tonart zählt die große Terz positiv, für
        // eine Moll-Tonart die kleine.
        double terzBonus = 0.0;
        if (terzW_ > 0.0) {
            const int r = k % 12;
            const double gross = prof[static_cast<size_t>((r + 4) % 12)];
            const double klein = prof[static_cast<size_t>((r + 3) % 12)];
            const double v = (gross - klein) / (gross + klein + 1e-9);
            terzBonus = terzW_ * (k < 12 ? v : -v);
        }
        // Der Kadenz-Beitrag ist nach oben begrenzt. Er soll zwischen Tonarten
        // entscheiden, die ohnehin dicht beieinander liegen – dort entsteht der
        // Quintfehler –, aber keine Tonart durchsetzen können, die zum Tonvorrat gar
        // nicht passt. Ohne die Grenze gewannen bei Gewicht 2 zwei Lieder eine Tonart
        // mit so schwacher Korrelation, dass die Erkennung ganz ausfiel.
        // Die Grenze ist gemessen: Bei 0,12 (der Spanne, in der bei „Assez" die
        // konkurrierenden Tonarten lagen) blieb die Kadenz völlig wirkungslos, ohne
        // Grenze riss sie zwei Lieder aus der Erkennung. 0,30 ist der Mittelweg.
        // Begrenzung bei 0,30, hart. Eine weiche Saettigung (tanh) waere die
        // naheliegende Alternative, ist hier aber gemessen SCHLECHTER: tanh ist konkav
        // und staucht die Abstaende schon im Arbeitsbereich - aus 0,19 gegen 0,11 wird
        // 0,168 gegen 0,105, und genau dieser Vorsprung entscheidet. Mit der Saettigung
        // fiel das Ergebnis von 12 auf 11 von 12 Liedern, bei jedem Gewicht.
        // Die harte Grenze bleibt im Arbeitsbereich linear und kappt nur Ausreisser;
        // der Preis ist, dass ein zu grosses Gewicht die Trennschaerfe verliert, weil
        // dann mehrere Tonarten auf der Grenze liegen (ab etwa 1,0 messbar).
        const double kadBonus = std::min(kadW_ * kadenz(k), 0.30);
        // Dasselbe Prinzip wie beim Kadenz-Beitrag: begrenzt, damit das Kriterium
        // zwischen dicht beieinanderliegenden Tonarten entscheidet, aber keine
        // durchsetzen kann, die zum Tonvorrat nicht passt.
        const double dauerBonus = std::min(dauerW_ * akkordDauer(k), 0.30);
        const double sc = co + bassW_ * bprof[static_cast<size_t>(k % 12)] + terzBonus +
                          kadBonus + dauerBonus;
        if (co > rawBest) {
            rawBest = co;
            raw_ = k;
        }
        score_[static_cast<size_t>(k)] = sc;
        if (sc > best) {
            best = sc;
            bk = k;
            bestCorr = co;
        }
        if (k == cur_) {
            cur = sc;
            curCorr = co;
        } else {
            if (sc > bestOther) bestOther = sc;
            if (curPc >= 0 && sendPc(k) != curPc && sc > bestOtherRoot) bestOtherRoot = sc;
        }
    }
    rel_ = bprof[static_cast<size_t>(bk % 12)];
    {   // Profil für die Fehlersuche sichern, auf die Summe 1 normiert
        double s2 = 0.0;
        for (int i = 0; i < 12; ++i) s2 += prof[static_cast<size_t>(i)];
        for (int i = 0; i < 12; ++i)
            prof_[static_cast<size_t>(i)] = s2 > 0 ? prof[static_cast<size_t>(i)] / s2 : 0.0;
    }

    // Sicherheit der angezeigten Tonart (nicht der gerade besten): So zeigt die Anzeige
    // bei einem neuen Lied ehrlich an, dass sie noch nicht sicher ist.
    if (cur_ < 0) {
        conf_ = 0.0;
        margin_ = 0.0;
        rootConf_ = 0.0;
        rootMargin_ = 0.0;
        rootHold_ = 0.0;
    } else {
        margin_ = cur - bestOther;
        rootMargin_ = cur - bestOtherRoot;
        curCorr_ = curCorr;
        // Beharrlichkeit: seit wann liegt der Grundton der angezeigten Tonart
        // ununterbrochen vorn? Diese Groesse sagt, wie eindeutig die Entscheidung ueber
        // die Zeit ist. Die Korrelation sagt etwas anderes - naemlich wie prototypisch
        // das Lied gebaut ist: Ein modales Stueck erreicht dort nie einen hohen Wert,
        // obwohl sein Grundton feststeht (gemessen an "Assez", E-mixolydisch: 0,58).
        // Ein einzelner Aussetzer darf die Dauer nicht loeschen, sonst zaehlt ein
        // Schritt mit knapp negativem Abstand 20 s Beharrlichkeit zunichte. Er kostet
        // deshalb doppelt, wie beim zweiten Wechselweg (langN_).
        if (rootMargin_ > 0.0) {
            rootHold_ += dtSec_;
        } else {
            rootHold_ = std::max(0.0, rootHold_ - 2.0 * dtSec_);
        }
        if (margin_ > 0.0) {
            hold_ += dtSec_;
        } else {
            hold_ = std::max(0.0, hold_ - 2.0 * dtSec_);
        }
        // Zwei Wege zur Sicherheit, es gilt der bessere:
        //   jetzt deutlich  = Uebereinstimmung x Abstand zur naechstbesten
        //   oder dauerhaft  = seit kHoldSec ununterbrochen vorn
        // Beide werden mit der Reife multipliziert, damit ein neues Lied bei 0 beginnt.
        // Gemessen an zehn Liedern (docs/stufe1_messwerte.md, Abschnitt 11): Der
        // Dauer-Weg hebt den Anteil der Zeit, in der gesendet werden darf, von 42 % auf
        // 60 %, ohne den Fehlalarm zu erhoehen (4,4 % in beiden Faellen).
        const double c1 = std::clamp((curCorr - 0.4) / 0.3, 0.0, 1.0);
        const double c3 = std::clamp(n_ / 160.0, 0.0, 1.0);
        conf_ = std::max(c1 * std::clamp(margin_ / 0.15, 0.0, 1.0),
                         std::clamp(hold_ / kHoldSec, 0.0, 1.0)) * c3;
        rootConf_ = std::max(c1 * std::clamp(rootMargin_ / 0.15, 0.0, 1.0),
                             std::clamp(rootHold_ / kHoldSec, 0.0, 1.0)) * c3;
    }
    // Gibt es überhaupt tonales Material? Geprüft wird die BESTE Korrelation im Feld,
    // nicht die der gewählten Tonart. Solange allein die Tonhäufigkeit entschied, war
    // das dasselbe; seit das Kadenz-Kriterium mitspricht, kann die Wahl auf eine Tonart
    // mit schwächerer Korrelation fallen – dann darf nicht die ganze Erkennung
    // ausfallen. Gemessen: Mit der alten Schranke lieferten zwei der zwölf Lieder gar
    // keine Tonart mehr, sobald die Kadenz mitzählte. Die zweite, mildere Schranke hält
    // weiterhin Fälle ab, in denen die Wahl völlig neben dem Tonvorrat liegt.
    if (rawBest < 0.4 || bestCorr < 0.25) {
        candN_ = 0;
        return false;
    }
    corr_ = bestCorr;
    if (bk == cur_) {
        candN_ = 0;
        return false;
    }
    if (bk == cand_) {
        ++candN_;
    } else {
        cand_ = bk;
        candN_ = 1;
    }
    // Hysterese, mit der Laufzeit strenger. Am Anfang eines Liedes soll die Erkennung
    // zügig einrasten (8 Bestätigungen ≈ 4 s, 0,08 Vorsprung), später soll sie nicht mehr
    // kippen, nur weil eine Passage lange eine andere Stufe betont.
    //
    // Gemessen an „Creep" (G-Dur): Ab 205 s betont das Outro C so stark, dass C-Dur mit
    // 0,12 bis 0,15 vorn lag und die Erkennung zweimal umsprang – das Lied bleibt aber
    // G-Dur. Mit dem wachsenden Mindestvorsprung reicht das nicht mehr.
    // Der Preis: Geht ein Lied ohne Pause in ein anderes über (DJ-Mix), dauert der
    // Wechsel länger. Deshalb sind beide Werte gedeckelt (12 s, 0,20), und nach einer
    // Pause von mehr als 2 s beginnt die Reife ohnehin wieder bei null.
    const double reife = std::clamp(n_ / 1200.0, 0.0, 1.0);  // 1200 Schritte ≈ 100 s
    const int needN = 8 + static_cast<int>(16.0 * reife);    // 8 … 24 Bestätigungen
    const double needMargin = 0.08 + 0.12 * reife;           // 0,08 … 0,20
    if (candN_ >= needN && (cur_ < 0 || best > cur + needMargin)) {
        cur_ = bk;
        candN_ = 0;
        langN_ = 0;
        return true;
    }

    // Zweiter Weg: hartnäckig statt deutlich.
    //
    // Der Weg oben verlangt einen klaren Vorsprung. Es gibt aber Stücke, in denen zwei
    // Tonarten fast gleichauf liegen und trotzdem eine davon richtig ist – gemessen an
    // „Assez" (Gobi Desert Collective, E-Dur): Dort rastete die Erkennung nach 10 s auf
    // e-Moll ein, und von Sekunde 40 bis zum Ende (225 s) lag E-Dur durchgehend vorn,
    // aber nur um 0,01 bis 0,11. Für den Weg oben zu wenig – und doch ist E-Dur richtig.
    //
    // Deshalb zählt hier die DAUER statt der Höhe: Wer zwei Minuten lang ununterbrochen
    // besser bewertet wird, bekommt die Anzeige, auch knapp. Ein Aussetzer kostet doppelt,
    // damit ein ständiges Hin und Her nicht durchrutscht – genau das unterscheidet diesen
    // Fall von „Creep", wo im Outro die Führung mehrfach wechselte.
    if (bk != cur_ && best > cur + 0.005) {
        if (bk == langCand_) {
            ++langN_;
        } else {
            langCand_ = bk;
            langN_ = 1;
        }
    } else if (langN_ > 0) {
        langN_ = std::max(0, langN_ - 2);
    }
    if (langN_ >= kLangSchritte && langCand_ >= 0) {
        cur_ = langCand_;
        langN_ = 0;
        candN_ = 0;
        return true;
    }
    return false;
}

std::string KeyDetector::chordName(int ch) {
    if (ch < 0) return "-";
    return name(ch);   // dieselbe Schreibweise wie die Tonart: Dur gross, Moll klein
}

}  // namespace bb
