#include "audio/media_file.h"

#include <windows.h>
// Reihenfolge wichtig: windows.h zuerst
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <algorithm>
#include <cstdio>

namespace bb {

namespace {

// Kleiner Helfer, damit jeder Rückgabepfad die COM-Zeiger freigibt
template <class T>
void release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string lowerExt(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return std::string();
    std::string e = path.substr(dot + 1);
    for (char& c : e) c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
    return e;
}

}  // namespace

bool readMedia(const std::string& path, WavData& out, std::string& err) {
    out.mono.clear();
    out.channels = 0;
    out.bits = 32;
    out.sampleRate = 0;

    // MFSTARTUP_LITE genügt: Wir brauchen nur den Source Reader, keine Wiedergabe.
    HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    if (FAILED(hr)) {
        err = "Media Foundation ließ sich nicht starten";
        return false;
    }

    IMFSourceReader* reader = nullptr;
    IMFMediaType* want = nullptr;
    IMFMediaType* got = nullptr;
    bool ok = false;

    const std::wstring wpath = widen(path);
    hr = MFCreateSourceReaderFromURL(wpath.c_str(), nullptr, &reader);
    if (FAILED(hr)) {
        err = "Datei ließ sich nicht öffnen oder das Format ist dem System unbekannt";
        goto ende;
    }

    // Nur die erste Tonspur lesen
    reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    reader->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);

    // Gewünschtes Format: 32-Bit-Gleitkomma. Die Media Foundation schaltet den passenden
    // Decoder und einen Wandler davor; Abtastrate und Kanalzahl bleiben wie in der Datei.
    hr = MFCreateMediaType(&want);
    if (FAILED(hr)) {
        err = "Medientyp ließ sich nicht anlegen";
        goto ende;
    }
    want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
    hr = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, want);
    if (FAILED(hr)) {
        err = "Datei enthält keine lesbare Tonspur";
        goto ende;
    }

    hr = reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, &got);
    if (FAILED(hr)) {
        err = "Format der Tonspur ließ sich nicht abfragen";
        goto ende;
    }
    {
        UINT32 ch = 0, sr = 0;
        got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch);
        got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr);
        if (ch == 0 || sr == 0) {
            err = "Tonspur meldet weder Kanalzahl noch Abtastrate";
            goto ende;
        }
        out.channels = static_cast<int>(ch);
        out.sampleRate = static_cast<double>(sr);

        for (;;) {
            DWORD flags = 0;
            IMFSample* sample = nullptr;
            hr = reader->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &sample);
            if (FAILED(hr)) {
                release(sample);
                err = "Fehler beim Dekodieren";
                goto ende;
            }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
                release(sample);
                break;
            }
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
                // Kommt bei Dateien mit wechselndem Format vor; dann stimmt der Mix nicht mehr.
                release(sample);
                err = "Die Datei wechselt mitten im Stück das Tonformat";
                goto ende;
            }
            if (!sample) continue;  // Lücke in der Spur: weiterlesen

            IMFMediaBuffer* buf = nullptr;
            if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buf)) && buf) {
                BYTE* data = nullptr;
                DWORD len = 0;
                if (SUCCEEDED(buf->Lock(&data, nullptr, &len))) {
                    const size_t frames = len / (sizeof(float) * ch);
                    const float* f = reinterpret_cast<const float*>(data);
                    const size_t start = out.mono.size();
                    out.mono.resize(start + frames);
                    for (size_t i = 0; i < frames; ++i) {
                        const float* p = f + i * ch;
                        out.mono[start + i] = ch > 1 ? (p[0] + p[1]) * 0.5f : p[0];
                    }
                    buf->Unlock();
                }
            }
            release(buf);
            release(sample);
        }
        ok = !out.mono.empty();
        if (!ok) err = "Die Datei enthält keine Tondaten";
    }

ende:
    release(got);
    release(want);
    release(reader);
    MFShutdown();
    return ok;
}

bool readAudio(const std::string& path, WavData& out, std::string& err) {
    if (lowerExt(path) == "wav") {
        if (readWav(path, out, err)) return true;
        // Manche .wav-Dateien enthalten komprimierte Daten; dann hilft die Media Foundation.
        std::string err2;
        if (readMedia(path, out, err2)) return true;
        return false;
    }
    return readMedia(path, out, err);
}

}  // namespace bb
