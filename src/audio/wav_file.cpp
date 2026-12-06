#include "audio/wav_file.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <share.h>

namespace bb {

namespace {

uint32_t rd32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
uint16_t rd16(const uint8_t* p) { return static_cast<uint16_t>(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8)); }

void wr32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back(static_cast<uint8_t>(x & 0xff));
    v.push_back(static_cast<uint8_t>((x >> 8) & 0xff));
    v.push_back(static_cast<uint8_t>((x >> 16) & 0xff));
    v.push_back(static_cast<uint8_t>((x >> 24) & 0xff));
}
void wr16(std::vector<uint8_t>& v, uint16_t x) {
    v.push_back(static_cast<uint8_t>(x & 0xff));
    v.push_back(static_cast<uint8_t>((x >> 8) & 0xff));
}
void wrTag(std::vector<uint8_t>& v, const char* t) {
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(t[i]));
}

}  // namespace

bool readWav(const std::string& path, WavData& out, std::string& err) {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f) {
        err = "Datei lässt sich nicht öffnen: " + path;
        return false;
    }
    std::vector<uint8_t> buf;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (size <= 44) {
        std::fclose(f);
        err = "Datei zu klein für WAV";
        return false;
    }
    buf.resize(static_cast<size_t>(size));
    const size_t got = std::fread(buf.data(), 1, buf.size(), f);
    std::fclose(f);
    buf.resize(got);

    if (std::memcmp(buf.data(), "RIFF", 4) != 0 || std::memcmp(buf.data() + 8, "WAVE", 4) != 0) {
        err = "Keine RIFF/WAVE-Datei";
        return false;
    }

    size_t p = 12;
    int fmt = 0, ch = 0, bits = 0;
    double sr = 0;
    const uint8_t* data = nullptr;
    size_t dataLen = 0;
    while (p + 8 <= buf.size()) {
        const char* id = reinterpret_cast<const char*>(buf.data() + p);
        const uint32_t len = rd32(buf.data() + p + 4);
        const size_t body = p + 8;
        if (std::memcmp(id, "fmt ", 4) == 0 && len >= 16) {
            fmt = rd16(buf.data() + body);
            ch = rd16(buf.data() + body + 2);
            sr = rd32(buf.data() + body + 4);
            bits = rd16(buf.data() + body + 14);
            if (fmt == 0xFFFE && len >= 40) fmt = rd16(buf.data() + body + 24);  // EXTENSIBLE
        } else if (std::memcmp(id, "data", 4) == 0) {
            data = buf.data() + body;
            dataLen = std::min(static_cast<size_t>(len), buf.size() - body);
            // Abgebrochener Mitschnitt: Wird BeatBridge hart beendet, steht im
            // Laengenfeld nur, was beim letzten Nachtragen bekannt war (schlimmstenfalls
            // 0), die Daten gehen aber weiter. Folgt hinter dem angegebenen Ende kein
            // Chunk-Kopf mehr, gehoert der Rest der Datei zu data - sonst fehlte der
            // zuletzt aufgenommene Teil, und das kann mitten im untersuchten Lied sein.
            const size_t rest = buf.size() - body;
            if (rest > dataLen) {
                const size_t nach = body + len + (len & 1u);
                bool weitererChunk = nach + 8 <= buf.size();
                for (size_t k = 0; weitererChunk && k < 4; ++k) {
                    const char z = static_cast<char>(buf[nach + k]);
                    if (z < 0x20 || z > 0x7E) weitererChunk = false;
                }
                if (!weitererChunk) dataLen = rest;
            }
        }
        p = body + len + (len & 1u);
    }
    if (!data || ch <= 0 || sr <= 0) {
        err = "fmt- oder data-Block fehlt";
        return false;
    }
    if (!((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32))) {
        err = "Format nicht unterstützt (nur PCM 16/24/32 Bit und Float 32 Bit)";
        return false;
    }

    const int bytesPerSample = bits / 8;
    const size_t frames = dataLen / static_cast<size_t>(bytesPerSample * ch);
    out.mono.resize(frames);
    out.sampleRate = sr;
    out.channels = ch;
    out.bits = bits;

    for (size_t i = 0; i < frames; ++i) {
        float v[2] = {0.0f, 0.0f};
        for (int c = 0; c < std::min(ch, 2); ++c) {
            const uint8_t* s = data + (i * static_cast<size_t>(ch) + static_cast<size_t>(c)) * bytesPerSample;
            if (fmt == 3) {
                float x;
                std::memcpy(&x, s, 4);
                v[c] = x;
            } else if (bits == 16) {
                v[c] = static_cast<int16_t>(rd16(s)) / 32768.0f;
            } else if (bits == 24) {
                int32_t x = static_cast<int32_t>((static_cast<uint32_t>(s[0]) << 8) | (static_cast<uint32_t>(s[1]) << 16) |
                                                 (static_cast<uint32_t>(s[2]) << 24));
                v[c] = static_cast<float>(x / 2147483648.0);
            } else {
                v[c] = static_cast<float>(static_cast<int32_t>(rd32(s)) / 2147483648.0);
            }
        }
        out.mono[i] = ch > 1 ? (v[0] + v[1]) * 0.5f : v[0];
    }
    return true;
}

bool writeWav16(const std::string& path, const std::vector<float>& mono, double sampleRate, std::string& err) {
    std::vector<uint8_t> h;
    const uint32_t dataBytes = static_cast<uint32_t>(mono.size() * 2);
    wrTag(h, "RIFF");
    wr32(h, 36 + dataBytes);
    wrTag(h, "WAVE");
    wrTag(h, "fmt ");
    wr32(h, 16);
    wr16(h, 1);
    wr16(h, 1);
    wr32(h, static_cast<uint32_t>(sampleRate));
    wr32(h, static_cast<uint32_t>(sampleRate) * 2);
    wr16(h, 2);
    wr16(h, 16);
    wrTag(h, "data");
    wr32(h, dataBytes);

    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") != 0 || !f) {
        err = "Datei lässt sich nicht schreiben: " + path;
        return false;
    }
    std::fwrite(h.data(), 1, h.size(), f);
    std::vector<int16_t> pcm(mono.size());
    for (size_t i = 0; i < mono.size(); ++i) {
        const float x = std::clamp(mono[i], -1.0f, 1.0f);
        pcm[i] = static_cast<int16_t>(x < 0 ? x * 32768.0f : x * 32767.0f);
    }
    std::fwrite(pcm.data(), 2, pcm.size(), f);
    std::fclose(f);
    return true;
}

WavWriter::~WavWriter() { close(); }

bool WavWriter::open(const std::string& path, double sampleRate, std::string& err) {
    close();
    // Mit Lesefreigabe oeffnen: Waehrend der Aufnahme soll ein anderes Programm die
    // Datei lesen koennen (eine Messreihe ueber eine Playlist laeuft eine halbe Stunde,
    // und das Protokoll der Titel braucht die Audioposition aus dem Kopf).
    f_ = _fsopen(path.c_str(), "wb", _SH_DENYWR);
    if (!f_) {
        err = "Datei laesst sich nicht schreiben: " + path;
        return false;
    }
    sr_ = sampleRate;
    samples_ = 0;
    // Kopf mit Platzhaltern fuer die beiden Laengenfelder; flush() traegt sie nach.
    std::vector<uint8_t> hd;
    wrTag(hd, "RIFF");
    wr32(hd, 36);
    wrTag(hd, "WAVE");
    wrTag(hd, "fmt ");
    wr32(hd, 16);
    wr16(hd, 1);
    wr16(hd, 1);
    wr32(hd, static_cast<uint32_t>(sampleRate));
    wr32(hd, static_cast<uint32_t>(sampleRate) * 2);
    wr16(hd, 2);
    wr16(hd, 16);
    wrTag(hd, "data");
    wr32(hd, 0);
    std::fwrite(hd.data(), 1, hd.size(), f_);
    return true;
}

void WavWriter::write(const float* mono, size_t n) {
    if (!f_ || n == 0) return;
    std::vector<int16_t> pcm(n);
    for (size_t i = 0; i < n; ++i) {
        const float x = std::clamp(mono[i], -1.0f, 1.0f);
        pcm[i] = static_cast<int16_t>(x < 0 ? x * 32768.0f : x * 32767.0f);
    }
    samples_ += std::fwrite(pcm.data(), 2, n, f_);
}

bool WavWriter::flush(std::string& err) {
    if (!f_) {
        err = "kein Mitschnitt offen";
        return false;
    }
    const uint32_t dataBytes = static_cast<uint32_t>(samples_ * 2);
    std::vector<uint8_t> b;
    wr32(b, 36 + dataBytes);
    std::fseek(f_, 4, SEEK_SET);
    std::fwrite(b.data(), 1, 4, f_);
    b.clear();
    wr32(b, dataBytes);
    std::fseek(f_, 40, SEEK_SET);
    std::fwrite(b.data(), 1, 4, f_);
    std::fseek(f_, 0, SEEK_END);  // weiterschreiben, wo die Aufnahme stand
    std::fflush(f_);
    return true;
}

void WavWriter::close() {
    if (!f_) return;
    std::string e;
    flush(e);
    std::fclose(f_);
    f_ = nullptr;
}

}  // namespace bb
