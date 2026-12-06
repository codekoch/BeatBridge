// MIDI-Ausgang über WinMM (midiOutShortMsg). Keine zusätzliche Bibliothek nötig.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace bb {

class MidiOut {
public:
    ~MidiOut();

    static std::vector<std::string> listPorts();

    bool open(int index, std::string& err);
    // Öffnet den ersten Ausgang, dessen Name den Text enthält (ohne Groß-/Kleinschreibung)
    bool openByName(const std::string& needle, std::string& err);
    void close();

    bool isOpen() const { return handle_ != nullptr; }
    const std::string& name() const { return name_; }
    int index() const { return index_; }

    void send1(uint8_t status);                                 // 0xF8, 0xFA, 0xFC
    void send3(uint8_t status, uint8_t d1, uint8_t d2);         // Note-On/Off usw.

private:
    void* handle_ = nullptr;
    std::string name_;
    int index_ = -1;
};

}  // namespace bb
