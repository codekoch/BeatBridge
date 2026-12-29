// BeatBridge.exe – Stufe 1: der zeitkritische Teil nativ.
//
//   WASAPI-Loopback  ->  Analyse (Takt, Instrumente, Abschnitte, Tonart)
//                        ->  MIDI-Clock in eigenem Thread (24 PPQN)
//                        ->  HTTP/WebSocket-Server für die vorhandene WebGL-Seite
//
// Bedienung: Konsolenfenster mit Statuszeile und Tasten (h zeigt die Liste).
// Einstellungen: beatbridge.ini neben der exe; liegt die exe in einem geschuetzten
// Ordner, wird nach %APPDATA%\\BeatBridge gespeichert.
#include <windows.h>
#include <conio.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "app/config.h"
#include "audio/wasapi_loopback.h"
#include "audio/wav_file.h"
#include "dsp/analyzer.h"
#include "midi/midi_clock.h"
#include "midi/midi_out.h"
#include "net/sha1_base64.h"
#include "net/embedded_web.h"
#include "net/ws_server.h"

namespace {

// Nach so vielen Sekunden ununterbrochener Führung geht der Grundton an den Deluge, auch
// wenn die Mindestsicherheit noch nicht erreicht ist. Gemessen an zehn Liedern: 20 s ist
// der beste Wert (15 s trifft seltener gleich richtig und korrigiert häufiger, 30 s ist
// langsamer ohne Gewinn). Siehe docs/stufe1_messwerte.md, Abschnitt 11.
constexpr double kSendHoldSec = 20.0;

std::string exeDir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring w(buf);
    const size_t p = w.find_last_of(L'\\');
    if (p != std::wstring::npos) w.resize(p);
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

// Laesst sich in diesem Ordner schreiben? Entscheidet, wo beatbridge.ini liegt:
// neben der exe (tragbar, etwa auf einem Stick) oder in %APPDATA%, wenn die exe in
// einem geschuetzten Ordner wie "Programme" liegt.
bool dateiDa(const std::string& pfad) {
    FILE* f = nullptr;
    if (fopen_s(&f, pfad.c_str(), "rb") != 0 || !f) return false;
    std::fclose(f);
    return true;
}

bool ordnerSchreibbar(const std::string& dir) {
    const std::string probe = dir + "\\bb_schreibtest.tmp";
    FILE* f = nullptr;
    if (fopen_s(&f, probe.c_str(), "wb") != 0 || !f) return false;
    std::fclose(f);
    std::remove(probe.c_str());
    return true;
}

bool dirHas(const std::string& dir, const std::string& file) {
    const std::string p = dir + "\\" + file;
    return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Autostart mit Windows: Eintrag unter HKCU\...\Run. Wird nur auf ausdrücklichen
// Befehl gesetzt (BeatBridge.exe --autostart ein|aus|status), nie von allein.
const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* kRunName = L"BeatBridge";

int autostart(const std::string& what) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ | KEY_WRITE, &key) != ERROR_SUCCESS) {
        std::printf("Autostart: Registry-Schlüssel lässt sich nicht öffnen.\n");
        return 1;
    }
    int rc = 0;
    if (what == "status") {
        wchar_t buf[1024] = {0};
        DWORD len = sizeof buf, type = 0;
        if (RegQueryValueExW(key, kRunName, nullptr, &type, reinterpret_cast<BYTE*>(buf), &len) == ERROR_SUCCESS) {
            char utf8[1024] = {0};
            WideCharToMultiByte(CP_UTF8, 0, buf, -1, utf8, sizeof utf8, nullptr, nullptr);
            std::printf("Autostart: EIN – %s\n", utf8);
        } else {
            std::printf("Autostart: aus\n");
        }
    } else if (what == "ein" || what == "an" || what == "on") {
        wchar_t exe[MAX_PATH] = {0};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring cmd = L"\"" + std::wstring(exe) + L"\"";
        if (RegSetValueExW(key, kRunName, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                           static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS)
            std::printf("Autostart eingeschaltet. BeatBridge startet künftig mit Windows.\n"
                        "Ausschalten mit: BeatBridge.exe --autostart aus\n");
        else {
            std::printf("Autostart ließ sich nicht eintragen.\n");
            rc = 1;
        }
    } else if (what == "aus" || what == "off") {
        const LSTATUS r = RegDeleteValueW(key, kRunName);
        if (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND)
            std::printf("Autostart ausgeschaltet.\n");
        else {
            std::printf("Autostart ließ sich nicht entfernen.\n");
            rc = 1;
        }
    } else {
        std::printf("Aufruf: BeatBridge.exe --autostart ein | aus | status\n");
        rc = 2;
    }
    RegCloseKey(key);
    return rc;
}

int findPort(const std::string& needle) {
    const auto ports = bb::MidiOut::listPorts();
    std::string want = needle;
    std::transform(want.begin(), want.end(), want.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
    if (want.empty()) return -1;
    for (size_t i = 0; i < ports.size(); ++i) {
        std::string p = ports[i];
        std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        if (p.find(want) != std::string::npos) return static_cast<int>(i);
    }
    return -1;
}

// Einstellungen, die die Seite anzeigt und ändern darf
struct UiState {
    double kickSens = 22, secSens = 50, midiOffset = 0, lead = 0, delugeMin = 80;
    int delugeOct = 60;  // Lage der gesendeten Grundton-Note; wirkt am Deluge hörbar
    bool clockOn = false, delugeOn = false;
    // Gewaehlte MIDI-Ausgaenge als Nummer in der Liste von MidiOut::listPorts().
    // Die Seite zeigt damit an, welcher Eintrag ausgewaehlt ist; -1 = keiner.
    int clockPort = -1, delugePort = -1;
    bool keyOn = true;   // Tonarterkennung; aus spart die teuerste Rechnung
    std::string device, port;
    double sampleRate = 48000;
};

std::string jsonEscape(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"' || c == '\\') { o.push_back('\\'); o.push_back(c); }
        else if (static_cast<unsigned char>(c) < 0x20) { o += " "; }
        else { o.push_back(c); }
    }
    return o;
}

// Zustand als JSON für die Seite. Das Spektrum geht als Base64 mit (1024 Bytes),
// damit die Seite ihre eigene Weiterverarbeitung unverändert benutzen kann.
std::string buildJson(const bb::AnalyzerState& s, bool midiFixed, double midiBpm, bool clockRunning,
                      const UiState& ui) {
    const std::string spec = bb::base64(s.freq, static_cast<size_t>(s.specBins));
    char buf[1536];
    std::snprintf(buf, sizeof buf,
                  "{\"bpm\":%.3f,\"period\":%.4f,\"locked\":%s,\"active\":%s,\"nextBeatIn\":%.3f,\"beat\":%lld,"
                  "\"conf\":%.2f,\"level\":%.4f,\"bass\":%.4f,\"mid\":%.4f,\"high\":%.4f,"
                  "\"kAge\":%.1f,\"kAmp\":%.3f,\"sAge\":%.1f,\"sAmp\":%.3f,\"hAge\":%.1f,\"hAmp\":%.3f,"
                  "\"secAge\":%.1f,\"novelty\":%.3f,\"key\":%d,\"keyCorr\":%.3f,\"keyConf\":%.3f,\"keyMargin\":%.3f,\"keyRootConf\":%.3f,"
                  "\"binHz\":%.6f,\"midiFixed\":%s,\"midiBpm\":%.2f,\"clock\":%s,"
                  "\"kickSens\":%.0f,\"secSens\":%.0f,\"midiOff\":%.0f,\"lead\":%.0f,\"delugeMin\":%.0f,\"dlOct\":%d,"
                  "\"clockOn\":%s,\"delugeOn\":%s,\"keyOn\":%s,\"clockPort\":%d,\"dlPort\":%d,"
                  "\"dev\":\"%s\",\"port\":\"%s\",\"sr\":%.0f,\"spec\":\"",
                  s.bpm, s.periodMs, s.locked ? "true" : "false", s.active ? "true" : "false", s.nextBeatInMs,
                  static_cast<long long>(s.beatCount), s.confidence, s.level, s.bassEnv, s.midEnv, s.highEnv,
                  std::min(s.kickAge, 99999.0), s.kickAmp, std::min(s.snareAge, 99999.0), s.snareAmp,
                  std::min(s.hatAge, 99999.0), s.hatAmp, std::min(s.sectionAge, 999999.0), s.novelty, s.keyIndex,
                  s.keyCorr, s.keyConf, s.keyMargin, s.keyRootConf, s.binHz, midiFixed ? "true" : "false", midiBpm,
                  clockRunning ? "true" : "false", ui.kickSens, ui.secSens, ui.midiOffset, ui.lead, ui.delugeMin, ui.delugeOct,
                  ui.clockOn ? "true" : "false", ui.delugeOn ? "true" : "false",
                  ui.keyOn ? "true" : "false", ui.clockPort, ui.delugePort,
                  jsonEscape(ui.device).c_str(),
                  jsonEscape(ui.port).c_str(), ui.sampleRate);
    std::string out(buf);
    out += spec;
    out += "\"}";
    return out;
}

// Liste der MIDI-Ausgaenge fuer die Auswahlfelder der Seite. Erkennbar daran,
// dass das Feld "ports" vorhanden ist - die Seite wendet sie dann nicht als
// Zustand an.
std::string portsJson(const std::vector<std::string>& ports, int clockPort, int dlPort) {
    std::string o = "{\"ports\":[";
    for (size_t i = 0; i < ports.size(); ++i) {
        if (i) o += ",";
        o += "\"" + jsonEscape(ports[i]) + "\"";
    }
    o += "],\"clockPort\":" + std::to_string(clockPort);
    o += ",\"dlPort\":" + std::to_string(dlPort) + "}";
    return o;
}

const char* keyNameDe(int k) {
    static std::string s;
    s = bb::KeyDetector::name(k);
    return s.c_str();
}

}  // namespace

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleTitleW(L"BeatBridge");

    const std::string dir = exeDir();
    // Die Seite liegt im Entwicklungsbaum unter ..\web, neben der ausgelieferten exe unter .\web
    std::string webDir = dir + "\\web";
    if (!dirHas(webDir, "beat-visualizer.html")) {
        const std::string up = dir + "\\..\\web";
        if (dirHas(up, "beat-visualizer.html")) webDir = up;
    }

    // Einstellungen: Gelesen wird bevorzugt neben der exe – so bleibt die Anwendung
    // tragbar (exe und ini auf einem Stick, Einstellungen reisen mit). Geschrieben
    // wird dorthin nur, wenn der Ordner das zulaesst; liegt die exe in einem
    // geschuetzten Ordner wie "Programme", geht das Speichern nach
    // %APPDATA%\\BeatBridge, statt mit einer Fehlermeldung zu enden.
    const std::string iniNebenExe = dir + "\\beatbridge.ini";
    std::string iniAppData;
    if (const char* app = std::getenv("APPDATA")) {
        if (*app) {
            const std::string d2 = std::string(app) + "\\BeatBridge";
            CreateDirectoryA(d2.c_str(), nullptr);
            iniAppData = d2 + "\\beatbridge.ini";
        }
    }
    const bool nebenExeSchreibbar = ordnerSchreibbar(dir);
    std::string iniPath = iniNebenExe;  // woher gelesen wird
    if (!dateiDa(iniNebenExe) && !iniAppData.empty() && dateiDa(iniAppData)) iniPath = iniAppData;
    // wohin gespeichert wird
    const std::string iniSave = (nebenExeSchreibbar || iniAppData.empty()) ? iniNebenExe : iniAppData;
    bb::Config cfg;
    const bool had = cfg.load(iniPath);
    cfg.applyDefaults();
    if (!had) cfg.save(iniSave);

    std::printf("BeatBridge – Echtzeit-Takterkennung, MIDI-Clock und Tonart (Stufe 1)\n");
    std::printf("Einstellungen: %s%s\n", iniPath.c_str(),
                iniSave == iniPath ? "" : (std::string("   (gespeichert wird nach ") + iniSave + ")").c_str());
    const bool seiteAufPlatte = dirHas(webDir, "beat-visualizer.html");
    std::printf("Seite:         %s\n",
                seiteAufPlatte ? (webDir + "\\beat-visualizer.html").c_str()
                               : "aus der exe (keine eigene Datei noetig)");

    bool openBrowser = cfg.flag("server.browseroeffnen", true);
    // Mitschnitt des Systemtons fuer die Fehlersuche (--record): Nur so laesst sich ein
    // Lied, das falsch erkannt wird, spaeter beliebig oft durch bb_offline schicken.
    std::string aufnahmeDatei;
    bool aufnahme = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--nobrowser") {
            openBrowser = false;
        } else if (a == "--record" && i + 1 < argc) {
            aufnahmeDatei = argv[++i];
            aufnahme = true;
        } else if (a == "--autostart") {
            return autostart(i + 1 < argc ? argv[i + 1] : "status");
        } else if (a == "--help" || a == "-h" || a == "/?") {
            std::printf("\nAufrufe:\n"
                        "  BeatBridge.exe                        startet Analyse, MIDI-Clock und Server\n"
                        "  BeatBridge.exe --nobrowser            ohne den Browser zu öffnen\n"
                        "  BeatBridge.exe --record <datei.wav>   Systemton mitschneiden (Taste w schreibt)\n"
                        "  BeatBridge.exe --ports                MIDI-Ausgänge auflisten\n"
                        "  BeatBridge.exe --autostart ein|aus|status   mit Windows starten\n");
            return 0;
        } else if (a == "--ports") {
            const auto ports = bb::MidiOut::listPorts();
            std::printf("MIDI-Ausgänge:\n");
            for (size_t k = 0; k < ports.size(); ++k) std::printf("  %zu: %s\n", k, ports[k].c_str());
            return 0;
        }
    }

    // --- Analyse ---
    std::unique_ptr<bb::Analyzer> an;
    std::atomic<bool> anReady{false};
    // Wird aus der INI gelesen und dort auch wieder gespeichert, damit der Wert in der
    // Datei steht und auffindbar ist (die Analyse selbst hat ihn als Standard).
    double snareKoerper = 300.0;
    bool offsetInit = false;
    double sr = 48000.0;

    bb::WasapiLoopback cap;
    cap.onStatus = [](const std::string& m) { std::printf("%s\n", m.c_str()); };
    cap.onFormat = [&](double rate, int ch) {
        sr = rate;
        an = std::make_unique<bb::Analyzer>(rate);
        an->setKickSensitivity(cfg.num("analyse.kickempfindlichkeit", 22));
        // Trennt Snare von der Spektralleckage der Kick; 0 schaltet es ab
        snareKoerper = cfg.num("analyse.snarekoerper", 300);
        an->instruments().setSnareBodyMax(snareKoerper / 100.0);
        // Tonarterkennung abschaltbar (spart die teuerste Rechnung der Analyse)
        an->setKeyEnabled(cfg.flag("analyse.tonart", true));
        an->setSectionSensitivity(cfg.num("analyse.abschnittsempfindlichkeit", 50));
        an->setLeadMs(cfg.num("analyse.vorlauf", 0));
        // Wie die Deluge-Ausgabe Moll abbildet; bestimmt, welche Tonarten für die
        // Grundton-Sicherheit als gleichwertig gelten (Paralleltonarten senden dieselbe Note)
        an->setKeyRelativeMajor(cfg.flag("deluge.mollalsdur", true));
        // Tonartprofil und Kadenz-Kriterium (beide an zwölf Liedern gemessen, siehe
        // docs/stufe1_messwerte.md). Das Profil 1 ist der Standard; seine Zahlen stammen
        // aus einem fremden Projekt (CC BY-SA 4.0, siehe THIRD-PARTY-NOTICES.md).
        an->setKeyProfile(static_cast<int>(cfg.num("analyse.tonartprofil", 1)));
        an->setKeyCadenceWeight(cfg.num("analyse.kadenz", 0) / 100.0);
        an->setKeyDurationWeight(cfg.num("analyse.akkorddauer", 60) / 100.0);
        anReady = true;
        (void)ch;
    };
    std::vector<float> mitschnitt;
    std::mutex mitMtx;
    cap.onAudio = [&](const float* mono, int n, double wallLast) {
        if (!anReady.load()) return;
        // Mitschnitt fuer die Fehlersuche: Ein Lied, das falsch erkannt wird, laesst sich
        // nur dann untersuchen, wenn es als Datei vorliegt und sich beliebig oft durch
        // bb_offline schicken laesst. Dieser Puffer ist nur die Uebergabe an die
        // Hauptschleife, die ihn in die Datei schreibt - Datei-I/O gehoert nicht in den
        // Aufnahme-Thread. Die Grenze von 60 s faengt den Fall ab, dass die
        // Hauptschleife haengt; der Mitschnitt selbst ist nicht begrenzt.
        if (aufnahme && mitschnitt.size() < static_cast<size_t>(sr * 60.0)) {
            std::lock_guard<std::mutex> lk(mitMtx);
            mitschnitt.insert(mitschnitt.end(), mono, mono + n);
        }
        // Versatz zwischen Audiozeit und Wanduhr aus dem QPC-Zeitstempel des Pakets
        if (wallLast > 0) {
            const double audioEnd = (an->samples() + n) / sr * 1000.0;
            const double measured = wallLast - audioEnd;
            if (!offsetInit) {
                an->setWallOffsetMs(measured);
                offsetInit = true;
            } else {
                const double cur = an->wallOffsetMs();
                if (std::fabs(measured - cur) > 100.0)
                    an->setWallOffsetMs(measured);  // Sprung (Gerätewechsel, Aussetzer): neu ausrichten
                else
                    an->setWallOffsetMs(cur + (measured - cur) * 0.05);
            }
        }
        an->process(mono, n);
    };

    std::string err;
    if (!cap.start(err)) {
        std::printf("\nFEHLER: %s\n", err.c_str());
        std::printf("Beenden mit einer beliebigen Taste.\n");
        (void)_getch();
        return 1;
    }
    while (!anReady.load()) Sleep(1);

    // Mitschnitt laufend in die Datei schreiben. Erst hier, weil die Abtastrate des
    // Geraets vorher nicht bekannt ist.
    bb::WavWriter schreiber;
    if (aufnahme) {
        std::string e;
        if (!schreiber.open(aufnahmeDatei, sr, e)) {
            std::printf("Mitschnitt nicht moeglich: %s\n", e.c_str());
            aufnahme = false;
        } else {
            std::printf("Mitschnitt:    laeuft nach %s\n", aufnahmeDatei.c_str());
        }
    }

    // --- MIDI ---
    bb::MidiOut midi, dlMidi;
    bb::MidiClock clock;
    const std::string clockName = cfg.str("midi.ausgang", "UM-ONE");
    const bool wantClock = cfg.flag("midi.clock", true);
    int clockIdx = findPort(clockName);
    if (wantClock) {
        if (clockIdx < 0) {
            const auto ports = bb::MidiOut::listPorts();
            std::printf("MIDI: kein Ausgang mit \"%s\" im Namen. Vorhanden:\n", clockName.c_str());
            for (size_t k = 0; k < ports.size(); ++k) std::printf("  %zu: %s\n", k, ports[k].c_str());
            if (!ports.empty()) {
                clockIdx = 0;
                std::printf("MIDI: benutze stattdessen \"%s\"\n", ports[0].c_str());
            }
        }
        if (clockIdx >= 0 && midi.open(clockIdx, err)) {
            clock.setOffsetMs(cfg.num("midi.versatz", 0));
            clock.setSendStartStop(cfg.flag("midi.startstop", true));
            clock.start(&midi, [&] {
                bb::BeatGrid g;
                const auto s = an->snapshot();
                g.locked = s.locked;
                g.periodMs = s.periodMs;
                g.nextBeatMs = s.oscNextMs;
                return g;
            });
            std::printf("MIDI-Clock: an \"%s\" (Versatz %.0f ms)\n", midi.name().c_str(), clock.offsetMs());
        } else if (clockIdx >= 0) {
            std::printf("MIDI: %s\n", err.c_str());
        }
    } else {
        std::printf("MIDI-Clock: aus (midi.clock=0)\n");
    }

    // --- Deluge-Grundton ---
    // ui steht hier schon, weil die Oktave zum Zustand gehört, den die Seite anzeigt
    // und ändern darf (sie wirkt am Deluge hörbar).
    UiState ui;
    bool dlOn = cfg.flag("deluge.grundton", false);
    const int dlCh = static_cast<int>(cfg.num("deluge.kanal", 16));
    ui.delugeOct = static_cast<int>(cfg.num("deluge.oktave", 60));
    const bool dlRel = cfg.flag("deluge.mollalsdur", true);
    const double dlMinConf = cfg.num("deluge.mindestsicherheit", 80);
    bb::MidiOut* dlOut = nullptr;
    int dlIdx = -1;   // Nummer des benutzten Ausgangs, fuer die Anzeige in der Seite
    // Kein eigener Ausgang gewaehlt: Die Grundton-Ausgabe benutzt den der Clock und
    // wandert mit, wenn der gewechselt wird. Das ist der haeufige Fall - der Deluge
    // haengt am UM-ONE, es gibt also keinen Port namens "Deluge".
    bool dlFolgtClock = false;
    {
        const std::string dlName = cfg.str("deluge.ausgang", "deluge");
        int idx = findPort(dlName);
        if (idx < 0 && midi.isOpen() && dlOn) {
            // Häufiger Fall: der Deluge hängt über den UM-ONE, es gibt also keinen Port
            // namens "Deluge". Dann denselben Ausgang wie die Clock benutzen.
            idx = clockIdx;
            // Leer heisst: Der Nutzer hat den Clock-Ausgang ausdruecklich gewaehlt (so
            // speichert die Seite es). Dann ist "kein Ausgang mit \"\" im Namen" irrefuehrend.
            if (dlName.empty())
                std::printf("Deluge: kein eigener Ausgang eingestellt – benutze den Clock-Ausgang \"%s\"\n",
                            midi.name().c_str());
            else
                std::printf("Deluge: kein Ausgang mit \"%s\" im Namen – benutze den Clock-Ausgang \"%s\"\n",
                            dlName.c_str(), midi.name().c_str());
        }
        if (idx >= 0 && idx == clockIdx && midi.isOpen()) {
            dlOut = &midi;  // derselbe Port: nicht zweimal öffnen
        } else if (idx < 0 && midi.isOpen()) {
            dlOut = &midi;  // kein eigener Port: die Taste [t] soll trotzdem funktionieren
        } else if (idx >= 0 && dlMidi.open(idx, err)) {
            dlOut = &dlMidi;
        } else if (dlOn) {
            std::printf("Deluge: kein MIDI-Ausgang verfügbar – Grundton-Ausgabe bleibt aus\n");
            dlOn = false;
        }
        dlIdx = dlOut ? dlOut->index() : -1;
        dlFolgtClock = (dlOut == &midi);
        if (dlOut && dlOn) {
            std::printf("Deluge: Grundton an \"%s\", Kanal %d, Oktave %d%s\n", dlOut->name().c_str(), dlCh, ui.delugeOct,
                        dlRel ? ", Moll als paralleles Dur" : "");
            std::printf("        Am Gerät nötig: SETTINGS > MIDI > CMD > TRANSPOSE einlernen (LEARN gedrückt\n"
                        "        halten und eine Note auf Kanal %d senden – Taste [t] sendet eine Lernnote),\n"
                        "        und SETTINGS > MIDI > TRANSPOSE auf CHROMATIC stellen.\n",
                        dlCh);
        }
    }

    // --- Server ---
    bb::WsServer server;
    const int port = static_cast<int>(cfg.num("server.port", 8750));
    // Die Seite steckt in der exe; eine Datei neben der exe hat Vorrang (siehe
    // src/net/embedded_web.h). So ist nur eine Datei zu verteilen.
    server.addEmbedded("/beat-visualizer.html", bb::kWebPage, bb::kWebPageLen);
    if (!server.start(port, webDir, err)) {
        std::printf("Server: %s\n", err.c_str());
    } else {
        std::printf("Server: http://127.0.0.1:%d/  (Quelle „BeatBridge“ in der Seite wählen)\n", port);
        if (openBrowser) {
            const std::string url = "http://127.0.0.1:" + std::to_string(port) + "/";
            ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
    server.onStatus = [](const std::string& m) { std::printf("\n%s\n", m.c_str()); };
    // Befehle von der Seite laufen über eine kleine Warteschlange und werden in der
    // Hauptschleife abgearbeitet – so fasst kein fremder Thread in die Einstellungen.
    std::mutex cmdMtx;
    std::vector<std::string> cmdQueue;
    server.onMessage = [&](const std::string& m) {
        if (m.size() > 200) return;
        std::lock_guard<std::mutex> lk(cmdMtx);
        if (cmdQueue.size() < 64) cmdQueue.push_back(m);
    };

    std::printf("\nTasten: [Leer] Clock fixieren/lösen  [m] Clock an/aus  [+/-] Versatz  [j] Jitter  "
                "[d] Grundton senden  [t] Lernnote für den Deluge  [r] Analyse zurücksetzen  [h] Hilfe  [q] Ende\n\n");

    // --- Hauptschleife: Zustand senden, Statuszeile, Tasten ---
    int lastKey = -1;  // zuletzt an den Deluge gesendeter Grundton (0..11), -1 = keiner
    double nextSend = bb::nowMs(), nextStatus = bb::nowMs();
    double nextRecFlush = bb::nowMs() + 10000.0;  // Mitschnitt-Kopf nachtragen
    double noteOffAt = 0;
    int noteOffNote = 0;
    bool run = true;
    int lastClients = 0;  // kommt ein Client dazu, bekommt er die Liste der MIDI-Ausgaenge
    // Der Port wird nur geöffnet, wenn die Clock laufen soll – also ist das der Zustand.
    // (clock.running() taugt hier nicht: der Thread hat beim Start noch nicht gesetzt.)
    bool clockWanted = midi.isOpen();
    // Getrennt davon, ob die Clock GERADE laeuft: ob der Nutzer sie haben WILL.
    // Ohne diese Trennung verliert ein Portwechsel ueber "- keiner -" die Clock
    // dauerhaft - sie liess sich danach nur noch ueber den Haken wiederholen.
    bool clockWish = wantClock;
    bool dlWish = dlOn;

    ui.kickSens = cfg.num("analyse.kickempfindlichkeit", 22);
    ui.secSens = cfg.num("analyse.abschnittsempfindlichkeit", 50);
    ui.midiOffset = clock.offsetMs();
    ui.lead = cfg.num("analyse.vorlauf", 0);
    ui.delugeMin = dlMinConf;
    ui.clockOn = clockWanted;
    ui.delugeOn = dlOn;
    ui.device = cap.deviceName();
    ui.port = midi.isOpen() ? midi.name() : std::string("–");
    ui.clockPort = midi.isOpen() ? clockIdx : -1;
    ui.delugePort = dlIdx;
    ui.keyOn = an ? an->keyEnabled() : true;
    ui.sampleRate = sr;

    auto startClock = [&] {
        clock.start(&midi, [&] {
            bb::BeatGrid g;
            const auto s = an->snapshot();
            g.locked = s.locked;
            g.periodMs = s.periodMs;
            g.nextBeatMs = s.oscNextMs;
            return g;
        });
        clock.setOffsetMs(ui.midiOffset);
        clock.setSendStartStop(cfg.flag("midi.startstop", true));
    };

    // Note an den Deluge senden (Grundton oder Lernnote) und 60 ms später wieder loslassen
    auto sendNote = [&](int note, const char* warum) {
        if (!dlOut) {
            std::printf("\nKein MIDI-Ausgang für den Deluge geöffnet.\n");
            return;
        }
        const uint8_t ch = static_cast<uint8_t>((dlCh - 1) & 15);
        dlOut->send3(static_cast<uint8_t>(0x90 | ch), static_cast<uint8_t>(note & 127), 100);
        noteOffAt = bb::nowMs() + 60.0;
        noteOffNote = note & 127;
        std::printf("\n%s: Note %d (%s%d) auf Kanal %d an \"%s\"\n", warum, note & 127,
                    bb::KeyDetector::rootName(note % 12).c_str(), note / 12 - 1, dlCh, dlOut->name().c_str());
    };

    auto sendRoot = [&](bool force) {
        const auto s = an->snapshot();
        if (s.keyIndex < 0) {
            if (force) std::printf("\nNoch keine Tonart erkannt\n");
            return;
        }
        const int root0 = s.keyIndex % 12;
        const int pc0 = (s.keyIndex >= 12 && dlRel) ? (root0 + 3) % 12 : root0;
        // Verglichen wird der GESENDETE Grundton, nicht die Tonart: Ein Wechsel zwischen
        // Paralleltonarten (e-Moll <-> G-Dur) ergibt dieselbe Note. Sie erneut zu senden
        // würde am Deluge laufende Noten abschneiden, ohne etwas zu ändern.
        if (!force && pc0 == lastKey) return;
        // Erst senden, wenn der Grundton sicher genug ist: ein Grundtonwechsel am Deluge
        // schneidet laufende Noten ab, den will man nicht auf Verdacht auslösen.
        // lastKey (der zuletzt gesendete Grundton) bleibt dabei unverändert, damit es
        // nachgeholt wird, sobald die Sicherheit reicht.
        //
        // Maßgeblich ist die Sicherheit des GRUNDTONS, nicht die der Tonart: Bei
        // Paralleltonarten (g-Moll / B-Dur) ist die Tonart-Sicherheit klein, weil der
        // Tonvorrat derselbe ist – der gesendete Grundton ist aber in beiden Fällen
        // gleich. Vorher wurde deshalb oft gar nichts gesendet, obwohl die Note feststand.
        // Gesendet wird, wenn die Sicherheit reicht ODER der Grundton schon lange genug
        // ununterbrochen vorn liegt.
        //
        // Der zweite Weg ist eine Vorgabe des Nutzers (1.12.2026): "Es wäre gut, wenn der
        // Ton möglichst schnell gesendet wird und sich zur Not nochmal ändert." An zehn
        // Liedern gemessen (Abschnitt 11 der Messwerte) senden damit alle zehn statt acht,
        // die erste Note kommt im Mittel nach 35 statt 70 s und ist in 8 von 10 Fällen
        // gleich richtig; der Preis sind zwei Korrekturen.
        //
        // Warum nicht einfach die Führungsdauer in die Sicherheit einrechnen (kHoldSec
        // auf 20 s): Dann stünde die Anzeige auch bei stabil falscher Erkennung auf 100 %
        // („You Ain't Seen Nothing Yet": 42 % vorher, 100 % danach) und die
        // Mindestsicherheit wäre als Stellhebel stumpf. Senden und Anzeigen sind zwei
        // verschiedene Fragen und bleiben getrennt.
        if (!force && s.keyRootConf * 100.0 < dlMinConf && s.keyRootHold < kSendHoldSec)
            return;
        const int pc = pc0;
        lastKey = pc;
        char warum[200];
        std::snprintf(warum, sizeof warum, "Tonart %s (%.0f %% sicher, Grundton %.0f %%) -> Grundton %s",
                      keyNameDe(s.keyIndex), 100.0 * s.keyConf, 100.0 * s.keyRootConf,
                      bb::KeyDetector::rootName(pc).c_str());
        sendNote(ui.delugeOct + pc, warum);
    };

    // MIDI-Ausgang der Clock im Betrieb wechseln (Befehl "midiport <nummer>" von der
    // Seite, -1 = keiner). Der Clock-Thread sendet auf diesen Port, deshalb wird er
    // zuerst angehalten: Ein close() mitten in midiOutShortMsg waere eine
    // Wettlaufsituation. clock.stop() sendet dabei 0xFC - richtig so, der Empfaenger
    // soll beim Portwechsel nicht weiterlaufen.
    auto setClockPort = [&](int idx) {
        const auto liste = bb::MidiOut::listPorts();
        if (idx >= static_cast<int>(liste.size())) idx = -1;
        if (clock.running()) clock.stop();
        clockWanted = false;
        midi.close();
        // Denselben Ausgang zweimal zu oeffnen lehnen die meisten MIDI-Treiber ab
        // (MMSYSERR_ALLOCATED; am DUO-CAPTURE EX gemessen). Haelt die Grundton-Ausgabe
        // ihn gerade mit eigenem Handle, wird sie zuerst losgelassen und teilt sich
        // danach den Port der Clock - sonst blieb die Clock stumm.
        bool dlTeiltJetzt = dlFolgtClock;
        if (idx >= 0 && dlOut == &dlMidi && dlMidi.index() == idx) {
            dlMidi.close();
            dlOut = nullptr;
            dlTeiltJetzt = true;
        }
        clockIdx = idx;
        if (idx >= 0) {
            std::string e;
            if (midi.open(idx, e)) {
                std::printf("\nMIDI-Ausgang: \"%s\"\n", midi.name().c_str());
            } else {
                std::printf("\nMIDI-Ausgang %d liess sich nicht oeffnen: %s\n", idx, e.c_str());
                clockIdx = -1;
            }
        } else {
            std::printf("\nMIDI-Ausgang: keiner gewaehlt - Clock aus\n");
        }
        if (clockWish && midi.isOpen()) { startClock(); clockWanted = true; }
        ui.clockOn = clockWanted;
        ui.port = midi.isOpen() ? midi.name() : std::string("–");
        ui.clockPort = midi.isOpen() ? clockIdx : -1;
        // Hat die Grundton-Ausgabe keinen eigenen Ausgang (der haeufige Fall: der Deluge
        // haengt am UM-ONE), dann folgt sie mit. Gefragt wird der Wunsch, nicht der
        // Ist-Zustand: Nach einem Umweg ueber "- keiner -" ist dlOut nullptr, und mit der
        // Ist-Abfrage kam die Ausgabe dann nicht mehr zurueck.
        if (dlTeiltJetzt) {
            dlFolgtClock = true;
            dlOut = midi.isOpen() ? &midi : nullptr;
            dlIdx = dlOut ? dlOut->index() : -1;
            ui.delugePort = dlIdx;
            if (!dlOut) { dlOn = false; ui.delugeOn = false; }
            else if (dlWish) { dlOn = true; ui.delugeOn = true; }
        }
        server.broadcast(portsJson(liste, ui.clockPort, ui.delugePort));
    };

    // Ausgang fuer den Deluge-Grundton wechseln. Ist es derselbe wie der der Clock,
    // wird derselbe Handle benutzt: Ein zweites midiOutOpen auf denselben Ausgang
    // schlaegt bei den meisten Treibern fehl (MMSYSERR_ALLOCATED).
    auto setDelugePort = [&](int idx) {
        const auto liste = bb::MidiOut::listPorts();
        if (idx >= static_cast<int>(liste.size())) idx = -1;
        if (dlOut == &dlMidi) dlMidi.close();
        dlOut = nullptr;
        if (idx >= 0 && idx == clockIdx && midi.isOpen()) {
            dlOut = &midi;
        } else if (idx >= 0) {
            std::string e;
            if (dlMidi.open(idx, e)) dlOut = &dlMidi;
            else std::printf("\nDeluge-Ausgang %d liess sich nicht oeffnen: %s\n", idx, e.c_str());
        }
        dlIdx = dlOut ? dlOut->index() : -1;
        ui.delugePort = dlIdx;
        // Nur der ausdrueckliche Griff auf den Clock-Port laesst die Ausgabe wieder
        // mitwandern; "- keiner -" heisst: aus, und zwar auch nach einem Portwechsel.
        dlFolgtClock = (idx >= 0 && idx == clockIdx);
        if (!dlOut) {
            dlOn = false;
            ui.delugeOn = false;
            std::printf("\nDeluge-Ausgang: keiner gewaehlt - Grundton-Ausgabe aus\n");
        } else {
            // Der Wunsch des Nutzers gilt weiter: Wer vorhin "keiner" gewaehlt hatte und
            // nun wieder einen Ausgang nimmt, muss den Haken nicht erneut setzen.
            dlOn = dlWish;
            ui.delugeOn = dlOn;
            std::printf("\nDeluge-Ausgang: \"%s\"\n", dlOut->name().c_str());
            // Gleich erneut senden: Nur so hoert man am Gerät, ob der neue Weg stimmt.
            if (dlOn) { lastKey = -1; sendRoot(true); }
        }
        server.broadcast(portsJson(liste, ui.clockPort, ui.delugePort));
    };

    // Einstellungen zurück in die INI schreiben
    auto saveSettings = [&] {
        cfg.setNum("analyse.kickempfindlichkeit", ui.kickSens);
        cfg.setNum("analyse.abschnittsempfindlichkeit", ui.secSens);
        cfg.setNum("analyse.snarekoerper", snareKoerper);
        cfg.set("analyse.tonart", ui.keyOn ? "1" : "0");
        cfg.setNum("midi.versatz", ui.midiOffset);
        cfg.setNum("analyse.vorlauf", ui.lead);
        cfg.set("midi.clock", ui.clockOn ? "1" : "0");
        cfg.set("deluge.grundton", ui.delugeOn ? "1" : "0");
        cfg.setNum("deluge.oktave", ui.delugeOct);
        // Der NAME, nicht die Nummer: Nummern verschieben sich, wenn ein Geraet an-
        // oder abgesteckt wird. Gesucht wird er beim Start als Teilstring, ein
        // vollstaendiger Name passt immer auf sich selbst.
        cfg.set("midi.ausgang", midi.isOpen() ? midi.name() : std::string());
        // Leer, wenn der Deluge am Clock-Port haengt: Dann greift beim Start der
        // Ersatzweg, der genau diesen Port nimmt.
        cfg.set("deluge.ausgang", (dlOut && dlOut != &midi) ? dlOut->name() : std::string());
        if (cfg.save(iniSave))
            std::printf("\nEinstellungen gespeichert: %s\n", iniSave.c_str());
        else
            std::printf("\nEinstellungen ließen sich nicht speichern: %s\n", iniSave.c_str());
    };

    // Mitschnitt als WAV sichern (Taste w oder Befehl "rec"). Die Datei ist das
    // Material, mit dem sich eine Fehlerkennung offline untersuchen laesst.
    auto schreibeMitschnitt = [&] {
        if (!aufnahme || !schreiber.offen()) {
            std::printf("\nKein Mitschnitt aktiv - die exe mit --record <datei.wav> starten\n");
            return;
        }
        // Rest wegschreiben, dann die Laengenfelder im Kopf nachtragen. Die Datei ist
        // danach lesbar, die Aufnahme laeuft weiter.
        std::vector<float> blk;
        {
            std::lock_guard<std::mutex> lk(mitMtx);
            blk.swap(mitschnitt);
        }
        schreiber.write(blk.data(), blk.size());
        std::string e2;
        if (schreiber.flush(e2))
            std::printf("\nMitschnitt: %.1f s in %s\n", schreiber.seconds(), aufnahmeDatei.c_str());
        else
            std::printf("\nMitschnitt liess sich nicht schreiben: %s\n", e2.c_str());
    };

    // Befehle von der Seite abarbeiten (siehe docs: Befehlskanal)
    auto processCommands = [&] {
        std::vector<std::string> cmds;
        {
            std::lock_guard<std::mutex> lk(cmdMtx);
            cmds.swap(cmdQueue);
        }
        for (const std::string& c : cmds) {
            char name[32] = {0};
            double v = 0;
            const int n = std::sscanf(c.c_str(), "%31s %lf", name, &v);
            if (n < 1) continue;
            const std::string cmd = name;
            if (cmd == "fix") {
                clock.toggleFix();
            } else if (cmd == "kick" && n == 2) {
                ui.kickSens = std::clamp(v, 0.0, 100.0);
                an->setKickSensitivity(ui.kickSens);
            } else if (cmd == "sec" && n == 2) {
                ui.secSens = std::clamp(v, 0.0, 100.0);
                an->setSectionSensitivity(ui.secSens);
            } else if (cmd == "midioff" && n == 2) {
                ui.midiOffset = std::clamp(v, -100.0, 200.0);
                clock.setOffsetMs(ui.midiOffset);
            } else if (cmd == "lead" && n == 2) {
                // Der Puls-Versatz wirkt in der Grafik; hier nur merken, damit er die
                // Sitzung überlebt, und für das erste Einrasten übernehmen
                ui.lead = std::clamp(v, -300.0, 300.0);
                an->setLeadMs(ui.lead);
            } else if (cmd == "clock" && n == 2) {
                const bool on = v != 0;
                clockWish = on;
                if (on && !clockWanted && midi.isOpen()) { startClock(); clockWanted = true; }
                else if (!on && clockWanted) { clock.stop(); clockWanted = false; }
                ui.clockOn = clockWanted;
            } else if (cmd == "deluge" && n == 2) {
                dlWish = (v != 0);
                dlOn = dlWish && dlOut != nullptr;
                ui.delugeOn = dlOn;
                if (dlOn) { lastKey = -1; sendRoot(false); }
            } else if (cmd == "oktave" && n == 2) {
                // Die Lage wirkt am Deluge hörbar, also gleich erneut senden: Nur dann
                // hört man beim Umstellen sofort, was sie bewirkt.
                ui.delugeOct = std::clamp(static_cast<int>(v), 0, 120);
                std::printf("\nOktave %d (C%d), von der Seite\n", ui.delugeOct, ui.delugeOct / 12 - 1);
                if (dlOn) sendRoot(true);
            } else if (cmd == "midiport" && n == 2) {
                setClockPort(static_cast<int>(v));
            } else if (cmd == "delugeport" && n == 2) {
                setDelugePort(static_cast<int>(v));
            } else if (cmd == "ports") {
                // Frisch abfragen: Geraete koennen im Betrieb angesteckt werden.
                server.broadcast(portsJson(bb::MidiOut::listPorts(), ui.clockPort, ui.delugePort));
            } else if (cmd == "key" && n == 2) {
                // Tonarterkennung an/aus. Aus spart die FFT 8192 samt Auswertung;
                // die Grundton-Ausgabe an den Deluge haengt daran und schweigt dann.
                an->setKeyEnabled(v != 0);
                ui.keyOn = (v != 0);
                std::printf("\nTonarterkennung %s\n", v != 0 ? "an" : "aus");
            } else if (cmd == "sendroot") {
                sendRoot(true);
            } else if (cmd == "learnnote") {
                sendNote(ui.delugeOct, "Lernnote");
            } else if (cmd == "reset") {
                an->tracker().reset();
                std::printf("\nTakterkennung zurückgesetzt (von der Seite)\n");
            } else if (cmd == "rec") {
                schreibeMitschnitt();
            } else if (cmd == "save") {
                saveSettings();
            }
        }
    };

    while (run) {
        const double now = bb::nowMs();

        if (now >= nextSend) {
            nextSend = now + 14.0;  // ca. 70 Nachrichten pro Sekunde
            const int nClients = server.clientCount();
            if (nClients > lastClients)
                server.broadcast(portsJson(bb::MidiOut::listPorts(), ui.clockPort, ui.delugePort));
            lastClients = nClients;
            if (nClients > 0) {
                auto s = an->snapshot();
                // Wichtig: Der Abstand zum nächsten Schlag wird erst JETZT berechnet, nicht
                // beim Analyseschritt. Sonst wäre er um das Alter der Momentaufnahme
                // (0 bis ca. 20 ms, schwankend) zu groß und die Grafik liefe unruhig.
                const double tSend = bb::nowMs();
                double nb = s.oscNextMs;
                if (s.periodMs > 0 && nb < tSend) nb += std::ceil((tSend - nb) / s.periodMs) * s.periodMs;
                s.nextBeatInMs = s.locked ? nb - tSend : 0.0;
                // Auch die Alter der Instrumententreffer auf den Sendezeitpunkt beziehen
                const double age = tSend - s.tMs;
                s.kickAge += age;
                s.snareAge += age;
                s.hatAge += age;
                s.sectionAge += age;
                // true = verwerfbar: Der Zustand geht rund 70-mal je Sekunde raus. Ist der
        // Sendepuffer eines Clients voll, wird diese Nachricht uebersprungen statt
        // blockierend gesendet - sonst haelt ein haengender Browser-Tab den Versand
        // an alle anderen auf. Die Portliste darunter geht weiter garantiert raus.
        server.broadcast(buildJson(s, clock.fixed(), clock.currentBpm(), clock.started(), ui), true);
            }
        }

        // Mitschnitt aus dem Uebergabepuffer in die Datei. Die Laengenfelder im Kopf
        // werden alle 10 s nachgetragen: Wird das Fenster mit X geschlossen, laeuft kein
        // Aufraeumen mehr - ohne das waere die Datei einer langen Messreihe unbrauchbar.
        if (aufnahme) {
            std::vector<float> blk;
            {
                std::lock_guard<std::mutex> lk(mitMtx);
                blk.swap(mitschnitt);
            }
            schreiber.write(blk.data(), blk.size());
            if (now >= nextRecFlush) {
                nextRecFlush = now + 10000.0;
                std::string e3;
                schreiber.flush(e3);
            }
        }

        processCommands();

        // Tonartwechsel an den Deluge
        if (dlOn && dlOut) sendRoot(false);
        if (noteOffAt > 0 && now >= noteOffAt && dlOut) {
            dlOut->send3(static_cast<uint8_t>(0x80 | ((dlCh - 1) & 15)), static_cast<uint8_t>(noteOffNote), 0);
            noteOffAt = 0;
        }

        if (now >= nextStatus) {
            nextStatus = now + 200.0;
            const auto s = an->snapshot();
            const auto st = clock.stats();
            char line[512];
            std::snprintf(line, sizeof line,
                          "\r%s %5.1f BPM  Pegel %3.0f%%  K%3.0f S%3.0f H%3.0f  Tonart %-8s %3.0f%%  Clock %s%5.1f  "
                          "Versand %+.3f/%.3f ms  Grafik %d   ",
                          s.locked ? (s.active ? "[Takt]" : "[hält]") : "[sucht]", s.bpm, s.level * 100.0,
                          100.0 * s.kickAmp * std::exp(-s.kickAge / s.kickTau),
                          100.0 * s.snareAmp * std::exp(-s.snareAge / s.snareTau),
                          100.0 * s.hatAmp * std::exp(-s.hatAge / s.hatTau), keyNameDe(s.keyIndex), 100.0 * s.keyConf,
                          clock.started() ? (clock.fixed() ? "fix " : "an  ") : "--  ", clock.currentBpm(),
                          st.meanLateMs, st.maxLateMs, server.clientCount());
            std::fputs(line, stdout);
            std::fflush(stdout);
        }

        while (_kbhit()) {
            const int c = _getch();
            std::printf("\n");
            if (c == 'q' || c == 'Q' || c == 27) {
                run = false;
            } else if (c == ' ') {
                clock.toggleFix();
                std::printf(clock.fixed() ? "MIDI-Clock fixiert – nur Drift wird nachgeführt\n"
                                          : "MIDI-Clock folgt wieder dem erkannten Tempo\n");
            } else if (c == 'm' || c == 'M') {
                if (clockWanted) {
                    clock.stop();
                    clockWanted = false;
                    clockWish = false;
                    std::printf("MIDI-Clock aus\n");
                } else if (midi.isOpen()) {
                    startClock();
                    clockWanted = true;
                    clockWish = true;
                    std::printf("MIDI-Clock an\n");
                } else {
                    std::printf("Kein MIDI-Ausgang geöffnet\n");
                }
                ui.clockOn = clockWanted;
            } else if (c == '+') {
                ui.midiOffset = std::min(200.0, clock.offsetMs() + 5.0);
                clock.setOffsetMs(ui.midiOffset);
                std::printf("Versatz %.0f ms (positiv = Clock früher)\n", clock.offsetMs());
            } else if (c == '-') {
                ui.midiOffset = std::max(-100.0, clock.offsetMs() - 5.0);
                clock.setOffsetMs(ui.midiOffset);
                std::printf("Versatz %.0f ms\n", clock.offsetMs());
            } else if (c == 's' || c == 'S') {
                saveSettings();
            } else if (c == 'j' || c == 'J') {
                const auto st = clock.stats();
                std::printf("Impulse gesendet: %lld\n", static_cast<long long>(st.sent));
                std::printf("Versand gegenüber Plan (Jitter des Sende-Threads): Mittel %+.3f ms, "
                            "Standardabweichung %.3f ms, größte Abweichung %.3f ms\n",
                            st.meanLateMs, st.sdLateMs, st.maxLateMs);
                std::printf("Impulsabstand (enthält die gewollte Phasenregelung): Soll %.3f ms, Mittel %.3f ms, "
                            "kleinster %.3f ms, größter %.3f ms, Standardabweichung %.3f ms\n",
                            st.expectedGapMs, st.meanGapMs, st.minGapMs, st.maxGapMs, st.sdGapMs);
                clock.resetStats();
                std::printf("(Zähler zurückgesetzt)\n");
            } else if (c == 'd' || c == 'D') {
                sendRoot(true);
            } else if (c == 't' || c == 'T') {
                // Lernnote: zum Einlernen von SETTINGS > MIDI > CMD > TRANSPOSE am Deluge.
                // Der Deluge lernt den ganzen Kanal, nicht die einzelne Note.
                sendNote(ui.delugeOct, "Lernnote");
                std::printf("Am Deluge: SETTINGS > MIDI > CMD > TRANSPOSE wählen, LEARN gedrückt halten,\n"
                            "dann diese Taste noch einmal drücken. Danach SETTINGS > MIDI > TRANSPOSE\n"
                            "auf CHROMATIC stellen (bei IN-SCALE werden tonleiterfremde Noten ignoriert).\n");
            } else if (c == 'o' || c == 'O') {
                // Oktave umschalten und den Grundton gleich erneut senden. Die Tonhöhenklasse
                // bleibt dieselbe, nur die Lage wechselt – nur so ist am Gerät zu sehen, ob
                // der Deluge die absolute Note überhaupt beachtet.
                static const int stufen[] = {36, 48, 60, 72};
                int i = 0;
                while (i < 4 && stufen[i] != ui.delugeOct) ++i;
                ui.delugeOct = (i >= 4) ? 60 : stufen[(i + 1) % 4];
                std::printf("Oktave %d (C%d) – mit [s] dauerhaft speichern\n", ui.delugeOct, ui.delugeOct / 12 - 1);
                sendRoot(true);
            } else if (c == 'w' || c == 'W') {
                schreibeMitschnitt();
            } else if (c == 'r' || c == 'R') {
                std::printf("Analyse zurückgesetzt – Hinweis: setzt Takt und Tonart neu auf\n");
                // Der Reset läuft im Audio-Thread, wenn der nächste Block kommt:
                // hier genügt das Zurücksetzen über den Tracker.
                an->tracker().reset();
            } else if (c == 'h' || c == 'H') {
                std::printf("[Leer] Clock fixieren/lösen   [m] Clock an/aus   [+/-] Versatz +-5 ms\n"
                            "[j] Jitter-Statistik          [d] Grundton erneut senden\n"
                            "[t] Lernnote an den Deluge    [o] Oktave 36/48/60/72 umschalten\n"
                            "[r] Takterkennung neu\n"
                            "[s] Einstellungen speichern   [q] Ende\n"
                            "Alles lässt sich auch in der Seite bedienen: http://127.0.0.1:%d/\n"
                            "Autostart mit Windows: BeatBridge.exe --autostart ein | aus | status\n",
                            port);
            }
            std::printf("\n");
        }

        Sleep(2);
    }

    std::printf("\nBeenden …\n");
    if (aufnahme) schreibeMitschnitt();
    clock.stop();
    server.stop();
    cap.stop();
    midi.close();
    dlMidi.close();
    return 0;
}
