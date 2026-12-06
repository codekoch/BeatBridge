// Schnittstelle der Analysekette für WebAssembly.
//
// Zweck: Die Seite soll dieselbe Analyse benutzen wie BeatBridge.exe, nicht eine zweite,
// in JavaScript nachgebaute. Alles unter src/dsp/ ist reines C++17 ohne
// Plattformabhängigkeit und lässt sich deshalb unverändert nach WebAssembly übersetzen.
// Damit gibt es weiterhin **eine** Implementierung: Jede Verbesserung an der Analyse
// wirkt in der exe und in der Seite zugleich.
//
// Entwurfsentscheidungen:
//
//  * Kein JSON, sondern ein Feld aus double-Werten in fester Reihenfolge (siehe unten).
//    Die Seite liest es über ein Float64Array. JSON 70-mal je Sekunde zu bauen und zu
//    zerlegen wäre unnötige Arbeit auf beiden Seiten.
//  * Das Byte-Spektrum wird getrennt abgeholt, weil es ein eigener Typ ist (Uint8Array)
//    und sich nicht jedes Mal ändert.
//  * Reines C (extern "C"), kein Embind: Das hält das Modul klein und die Anbindung
//    durchschaubar.
//
// Die Reihenfolge der Werte muss mit der Tabelle in web/beat-visualizer.html
// übereinstimmen. Wird hier etwas eingefügt, dann **nur am Ende** – sonst liest die
// Seite stillschweigend falsche Felder.
#include <cstdint>
#include <cstring>
#include <new>

#include "dsp/analyzer.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

namespace {

// Reihenfolge der Werte in bb_state(). Nur am Ende erweitern!
enum StateIndex : int {
    S_BPM = 0,       // Tempo des Taktgebers
    S_PERIOD,        // Schlagabstand in ms
    S_LOCKED,        // 0/1
    S_ACTIVE,        // 0/1
    S_NEXTBEAT,      // ms bis zum nächsten Schlag
    S_BEAT,          // fortlaufende Schlagnummer
    S_CONF,          // Vertrauen der Takterkennung
    S_LEVEL,         // Gesamtpegel 0..1
    S_BASS,
    S_MID,
    S_HIGH,
    S_KAGE,          // ms seit der letzten Kick
    S_KAMP,
    S_SAGE,
    S_SAMP,
    S_HAGE,
    S_HAMP,
    S_SECAGE,        // ms seit dem letzten Abschnittswechsel
    S_NOVELTY,
    S_KEY,           // 0..11 Dur, 12..23 Moll, -1 unbekannt
    S_KEYCORR,
    S_KEYCONF,
    S_KEYMARGIN,
    S_KEYROOTCONF,
    S_KEYROOTHOLD,
    S_BINHZ,
    S_SPECBINS,
    S_AUDIOMS,       // Audiozeit seit dem Start in ms
    S_TRACKERBPM,    // letzte Rohschätzung der Takterkennung
    S_SNAPMS,        // Analysezeit der Momentaufnahme (s.tMs) - siehe unten
    S_COUNT
};

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE int bb_state_count() { return S_COUNT; }

EMSCRIPTEN_KEEPALIVE void* bb_create(double sampleRate) {
    return new (std::nothrow) bb::Analyzer(sampleRate);
}

EMSCRIPTEN_KEEPALIVE void bb_destroy(void* h) { delete static_cast<bb::Analyzer*>(h); }

EMSCRIPTEN_KEEPALIVE void bb_reset(void* h) {
    if (h) static_cast<bb::Analyzer*>(h)->reset();
}

// Mono-Samples einspeisen. Die Blockgröße ist beliebig; im AudioWorklet sind es 128.
EMSCRIPTEN_KEEPALIVE void bb_process(void* h, const float* mono, int n) {
    if (h && mono && n > 0) static_cast<bb::Analyzer*>(h)->process(mono, n);
}

// Zustand in ein Feld von bb_state_count() double-Werten schreiben.
EMSCRIPTEN_KEEPALIVE void bb_state(void* h, double* out) {
    if (!h || !out) return;
    const auto s = static_cast<bb::Analyzer*>(h)->snapshot();
    out[S_BPM] = s.bpm;
    out[S_PERIOD] = s.periodMs;
    out[S_LOCKED] = s.locked ? 1.0 : 0.0;
    out[S_ACTIVE] = s.active ? 1.0 : 0.0;
    out[S_NEXTBEAT] = s.nextBeatInMs;
    out[S_BEAT] = static_cast<double>(s.beatCount);
    out[S_CONF] = s.confidence;
    out[S_LEVEL] = s.level;
    out[S_BASS] = s.bassEnv;
    out[S_MID] = s.midEnv;
    out[S_HIGH] = s.highEnv;
    out[S_KAGE] = s.kickAge;
    out[S_KAMP] = s.kickAmp;
    out[S_SAGE] = s.snareAge;
    out[S_SAMP] = s.snareAmp;
    out[S_HAGE] = s.hatAge;
    out[S_HAMP] = s.hatAmp;
    out[S_SECAGE] = s.sectionAge;
    out[S_NOVELTY] = s.novelty;
    out[S_KEY] = s.keyIndex;
    out[S_KEYCORR] = s.keyCorr;
    out[S_KEYCONF] = s.keyConf;
    out[S_KEYMARGIN] = s.keyMargin;
    out[S_KEYROOTCONF] = s.keyRootConf;
    out[S_KEYROOTHOLD] = s.keyRootHold;
    out[S_BINHZ] = s.binHz;
    out[S_SPECBINS] = s.specBins;
    out[S_AUDIOMS] = static_cast<bb::Analyzer*>(h)->audioMs();
    /* Analysezeit der Momentaufnahme. nextBeatInMs und die Instrumenten-Alter sind
       RELATIV DAZU gerechnet, nicht relativ zum Ende der eingespeisten Samples. Die exe
       rechnet sie deshalb in main.cpp beim Senden neu ("Der Abstand zum naechsten Schlag
       wird erst JETZT berechnet, nicht beim Analyseschritt. Sonst waere er um das Alter
       der Momentaufnahme (0 bis ca. 20 ms, schwankend) zu gross und die Grafik liefe
       unruhig."). Der WebAssembly-Weg hatte diesen Schritt nicht - gemessen am Demo-Beat
       lag der Pruefklick dadurch im Mittel 16,5 ms vor der Kick, bei einem Median der
       Abweichung von 15,6 ms gegen 4,8 ms in der exe-Variante. Mit diesem Wert kann die
       Seite dasselbe tun. */
    out[S_SNAPMS] = s.tMs;
    out[S_TRACKERBPM] = s.trackerBpm;
}

// Byte-Spektrum holen; gibt die Zahl der geschriebenen Einträge zurück.
EMSCRIPTEN_KEEPALIVE int bb_spectrum(void* h, unsigned char* out, int max) {
    if (!h || !out || max <= 0) return 0;
    const auto s = static_cast<bb::Analyzer*>(h)->snapshot();
    const int n = s.specBins < max ? s.specBins : max;
    std::memcpy(out, s.freq, static_cast<size_t>(n));
    return n;
}

// --- Bedienelemente, dieselben wie in der exe ---
EMSCRIPTEN_KEEPALIVE void bb_set_kick(void* h, double v) {
    if (h) static_cast<bb::Analyzer*>(h)->setKickSensitivity(v);
}
EMSCRIPTEN_KEEPALIVE void bb_set_section(void* h, double v) {
    if (h) static_cast<bb::Analyzer*>(h)->setSectionSensitivity(v);
}
// Obergrenze Koerper/Snare in Prozent (300 = Standard, 0 = Kriterium aus).
// Trennt die Snare von der Spektralleckage der Kick - siehe setSnareBodyMax.
EMSCRIPTEN_KEEPALIVE void bb_set_snare_body(void* h, double prozent) {
    if (h) static_cast<bb::Analyzer*>(h)->instruments().setSnareBodyMax(prozent / 100.0);
}
// Tonarterkennung an/aus (1/0). Aus spart die FFT 8192 samt Auswertung.
EMSCRIPTEN_KEEPALIVE void bb_set_key_enabled(void* h, int on) {
    if (h) static_cast<bb::Analyzer*>(h)->setKeyEnabled(on != 0);
}
EMSCRIPTEN_KEEPALIVE void bb_set_lead(void* h, double ms) {
    if (h) static_cast<bb::Analyzer*>(h)->setLeadMs(ms);
}
EMSCRIPTEN_KEEPALIVE void bb_set_key_profile(void* h, int p) {
    if (h) static_cast<bb::Analyzer*>(h)->setKeyProfile(p);
}
EMSCRIPTEN_KEEPALIVE void bb_set_relative_major(void* h, int on) {
    if (h) static_cast<bb::Analyzer*>(h)->setKeyRelativeMajor(on != 0);
}

}  // extern "C"
