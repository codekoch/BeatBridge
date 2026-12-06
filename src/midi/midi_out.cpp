#include "midi/midi_out.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>

namespace bb {

namespace {
std::string wideToUtf8(const wchar_t* w) {
    if (!w) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
    return s;
}
}  // namespace

MidiOut::~MidiOut() { close(); }

std::vector<std::string> MidiOut::listPorts() {
    std::vector<std::string> out;
    const UINT n = midiOutGetNumDevs();
    for (UINT i = 0; i < n; ++i) {
        MIDIOUTCAPSW caps{};
        if (midiOutGetDevCapsW(i, &caps, sizeof caps) == MMSYSERR_NOERROR) out.push_back(wideToUtf8(caps.szPname));
        else out.push_back("(unbekannt)");
    }
    return out;
}

bool MidiOut::open(int index, std::string& err) {
    close();
    const auto ports = listPorts();
    if (index < 0 || index >= static_cast<int>(ports.size())) {
        err = "MIDI-Ausgang " + std::to_string(index) + " gibt es nicht (" + std::to_string(ports.size()) + " vorhanden)";
        return false;
    }
    HMIDIOUT h = nullptr;
    const MMRESULT r = midiOutOpen(&h, static_cast<UINT>(index), 0, 0, CALLBACK_NULL);
    if (r != MMSYSERR_NOERROR) {
        err = "MIDI-Ausgang \"" + ports[static_cast<size_t>(index)] + "\" lässt sich nicht öffnen (Fehler " +
              std::to_string(r) + "). Wird er von einem anderen Programm benutzt?";
        return false;
    }
    handle_ = h;
    name_ = ports[static_cast<size_t>(index)];
    index_ = index;
    return true;
}

bool MidiOut::openByName(const std::string& needle, std::string& err) {
    const auto ports = listPorts();
    if (ports.empty()) {
        err = "Kein MIDI-Ausgang gefunden. Gerät anschließen oder einen virtuellen Port (z. B. loopMIDI) einrichten.";
        return false;
    }
    const std::string want = lower(needle);
    if (!want.empty()) {
        for (size_t i = 0; i < ports.size(); ++i)
            if (lower(ports[i]).find(want) != std::string::npos) return open(static_cast<int>(i), err);
    }
    err = "Kein MIDI-Ausgang mit \"" + needle + "\" im Namen.";
    return false;
}

void MidiOut::close() {
    if (!handle_) return;
    midiOutReset(static_cast<HMIDIOUT>(handle_));
    midiOutClose(static_cast<HMIDIOUT>(handle_));
    handle_ = nullptr;
    name_.clear();
    index_ = -1;
}

void MidiOut::send1(uint8_t status) {
    if (!handle_) return;
    midiOutShortMsg(static_cast<HMIDIOUT>(handle_), static_cast<DWORD>(status));
}

void MidiOut::send3(uint8_t status, uint8_t d1, uint8_t d2) {
    if (!handle_) return;
    const DWORD msg = static_cast<DWORD>(status) | (static_cast<DWORD>(d1) << 8) | (static_cast<DWORD>(d2) << 16);
    midiOutShortMsg(static_cast<HMIDIOUT>(handle_), msg);
}

}  // namespace bb
