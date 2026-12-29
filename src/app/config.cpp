#include "app/config.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace bb {

namespace {
std::string trim(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
    return s;
}
}  // namespace

bool Config::load(const std::string& path) {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f) return false;
    char line[512];
    std::string section;
    bool ersteZeile = true;
    while (std::fgets(line, sizeof line, f)) {
        std::string s = trim(line);
        if (ersteZeile) {
            ersteZeile = false;
            // UTF-8-Kennung (BOM) am Dateianfang entfernen. Editoren schreiben sie oft
            // mit; ohne diese Zeile würde der erste Abschnitt – meist [analyse] – nicht
            // erkannt, und alle Werte darin fielen still auf die Vorgaben zurück.
            if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF &&
                static_cast<unsigned char>(s[1]) == 0xBB && static_cast<unsigned char>(s[2]) == 0xBF)
                s.erase(0, 3);
        }
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;
        if (s.front() == '[' && s.back() == ']') {
            section = lower(trim(s.substr(1, s.size() - 2)));
            continue;
        }
        const size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = lower(trim(s.substr(0, eq)));
        const std::string val = trim(s.substr(eq + 1));
        v_[section.empty() ? key : section + "." + key] = val;
    }
    std::fclose(f);
    return true;
}

// Erklärungen, die beim Schreiben über den jeweiligen Wert kommen. Ohne sie wäre die
// Datei nach dem ersten Speichern aus der Seite heraus nicht mehr selbsterklärend.
static const char* commentFor(const std::string& key) {
    if (key == "analyse.kickempfindlichkeit") return "Kick-Empfindlichkeit 0..100 (Starteinstellung der Browser-Version: 22)";
    if (key == "analyse.tonartprofil") return "Tonartprofil: 1 = aus ifeelvoid/keyfinder (10 von 12 Testliedern richtig), 0 = Temperley (8 von 12). Profil 1 steht unter CC BY-SA 4.0, siehe THIRD-PARTY-NOTICES.md";
    if (key == "analyse.kadenz") return "Gewicht der Akkordfolge für die Tonart in Prozent (0 = aus)";
    if (key == "analyse.akkorddauer") return "Gewicht der Akkorddauer für die Tonart in Prozent (60 = Standard, 0 = aus)";
    if (key == "analyse.abschnittsempfindlichkeit") return "Empfindlichkeit für Abschnittswechsel 0..100 (Standard 50)";
    if (key == "analyse.snarekoerper")
        return "Snare nur, wenn der Zuwachs bei 150-400 Hz unter diesem Vielfachen des\n; Snare-Bands liegt (Prozent; 300 = Standard, trennt die Kick-Leckage ab, 0 = aus)";
    if (key == "analyse.tonart")
        return "Tonarterkennung (1/0). Aus spart die teuerste Rechnung der Analyse\n"
               "; (FFT 8192); die Grundton-Ausgabe an den Deluge schweigt dann";
    if (key == "analyse.vorlauf") return "Puls-Versatz der Grafik in ms, 0 = ohne, positiv = Grafik früher";
    if (key == "midi.clock") return "MIDI-Clock senden (1/0)";
    if (key == "midi.ausgang")
        return "Ausgang: Namensteil genügt, ohne Groß-/Kleinschreibung.\n"
               "; In der Seite im Betrieb wählbar; „Als Starteinstellung speichern“ schreibt hierher";
    if (key == "midi.startstop") return "Start (0xFA) und Stop (0xFC) mitsenden";
    if (key == "midi.versatz") return "Versatz in ms, positiv = Clock früher";
    if (key == "deluge.grundton") return "Grundton der erkannten Tonart als Note senden (TRANSPOSE-Kanal)";
    if (key == "deluge.ausgang")
        return "Leer oder unbekannt: es wird der Clock-Ausgang benutzt (der Normalfall,\n"
               "; wenn der Deluge am UM-ONE haengt). In der Seite im Betrieb waehlbar";
    if (key == "deluge.kanal") return "MIDI-Kanal, auf dem TRANSPOSE am Deluge eingelernt ist";
    if (key == "deluge.oktave") return "36 = C2, 48 = C3, 60 = C4, 72 = C5";
    if (key == "deluge.mollalsdur") return "Moll als paralleles Dur senden (a-Moll -> C)";
    if (key == "deluge.mindestsicherheit") return "Grundton erst ab dieser Sicherheit der Tonart senden (Prozent)";
    if (key == "server.port") return "Port des eingebauten Servers (nur 127.0.0.1)";
    if (key == "server.browseroeffnen") return "Beim Start den Browser öffnen (1/0)";
    return nullptr;
}

bool Config::save(const std::string& path) const {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") != 0 || !f) return false;
    std::fprintf(f, "; BeatBridge – Einstellungen\n"
                    "; Wird auch von der Seite geschrieben (Knopf „Einstellungen in BeatBridge speichern“).\n"
                    "; Nach dem Ändern von Hand die exe neu starten.\n");
    std::string cur;
    // Nach Abschnitten gruppiert schreiben
    std::vector<std::string> keys;
    for (const auto& kv : v_) keys.push_back(kv.first);
    for (const auto& k : keys) {
        const size_t dot = k.find('.');
        const std::string sec = dot == std::string::npos ? "" : k.substr(0, dot);
        const std::string name = dot == std::string::npos ? k : k.substr(dot + 1);
        if (sec != cur) {
            std::fprintf(f, "\n[%s]\n", sec.c_str());
            cur = sec;
        }
        if (const char* c = commentFor(k)) std::fprintf(f, "; %s\n", c);
        std::fprintf(f, "%s=%s\n", name.c_str(), v_.at(k).c_str());
    }
    std::fclose(f);
    return true;
}

std::string Config::str(const std::string& key, const std::string& def) const {
    const auto it = v_.find(lower(key));
    return it == v_.end() ? def : it->second;
}

double Config::num(const std::string& key, double def) const {
    const auto it = v_.find(lower(key));
    if (it == v_.end() || it->second.empty()) return def;
    return std::atof(it->second.c_str());
}

bool Config::flag(const std::string& key, bool def) const {
    const auto it = v_.find(lower(key));
    if (it == v_.end()) return def;
    const std::string s = lower(trim(it->second));
    return s == "1" || s == "ja" || s == "an" || s == "true" || s == "yes" || s == "on";
}

void Config::set(const std::string& key, const std::string& value) { v_[lower(key)] = value; }

void Config::setNum(const std::string& key, double value) {
    char buf[64];
    if (value == static_cast<double>(static_cast<long long>(value)))
        std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(value));
    else
        std::snprintf(buf, sizeof buf, "%.4f", value);
    v_[lower(key)] = buf;
}

void Config::applyDefaults() {
    auto def = [this](const char* k, const char* v) {
        if (v_.find(k) == v_.end()) v_[k] = v;
    };
    // Starteinstellungen wie in der Browser-Version
    def("analyse.kickempfindlichkeit", "22");
    def("analyse.abschnittsempfindlichkeit", "50");
    def("analyse.vorlauf", "0");
    // An drei Testsignalen gemessen (docs/stufe1_messwerte.md, Abschnitt 18)
    def("analyse.snarekoerper", "300");
    def("analyse.tonart", "1");
    def("midi.clock", "1");
    def("midi.ausgang", "UM-ONE");
    def("midi.startstop", "1");
    def("midi.versatz", "0");
    def("deluge.grundton", "1");
    def("deluge.ausgang", "deluge");
    def("deluge.kanal", "16");
    def("deluge.oktave", "60");
    def("deluge.mollalsdur", "1");
    def("deluge.mindestsicherheit", "80");
    def("server.port", "8750");
    def("server.browseroeffnen", "1");
}

}  // namespace bb
