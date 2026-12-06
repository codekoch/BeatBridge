// Einstellungen in einer INI-Datei neben der exe (beatbridge.ini).
// Bewusst ohne externe Bibliothek: Abschnitte in [eckigen Klammern], Zeilen key=wert,
// Kommentare mit ; oder #.
#pragma once
#include <map>
#include <string>

namespace bb {

class Config {
public:
    bool load(const std::string& path);
    bool save(const std::string& path) const;

    std::string str(const std::string& key, const std::string& def) const;
    double num(const std::string& key, double def) const;
    bool flag(const std::string& key, bool def) const;
    void set(const std::string& key, const std::string& value);
    void setNum(const std::string& key, double value);

    // Setzt alle Werte, die noch fehlen, auf die Starteinstellungen der HTML-Version
    void applyDefaults();

private:
    std::map<std::string, std::string> v_;  // Schlüssel: "abschnitt.name"
};

}  // namespace bb
