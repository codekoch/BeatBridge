#include "audio/wasapi_loopback.h"

#include <windows.h>
// clang-format off
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <avrt.h>
// clang-format on

#include <algorithm>
#include <cmath>
#include <vector>

namespace bb {

namespace {
double qpcFreq() {
    static double f = [] {
        LARGE_INTEGER li;
        QueryPerformanceFrequency(&li);
        return static_cast<double>(li.QuadPart);
    }();
    return f;
}
std::string wideToUtf8(const wchar_t* w) {
    if (!w) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}
}  // namespace

double nowMs() {
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return static_cast<double>(li.QuadPart) / qpcFreq() * 1000.0;
}

struct WasapiLoopback::Impl {
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    WAVEFORMATEX* mix = nullptr;
    bool isFloat = false;
    int bits = 32;
    std::vector<float> mono;
    std::vector<float> zeros;
};

WasapiLoopback::~WasapiLoopback() {
    stop();
    delete impl_;
}

bool WasapiLoopback::start(std::string& err) {
    if (running_.load()) return true;
    if (!impl_) impl_ = new Impl();
    stop_ = false;
    // Der Stream wird im Aufnahme-Thread geöffnet (COM-Apartment dort)
    std::string openErr;
    bool ok = false;
    std::atomic<bool> done{false};
    th_ = std::thread([this, &openErr, &ok, &done] {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        const bool comOk = SUCCEEDED(hr);
        ok = openStream(openErr);
        done = true;
        if (ok) {
            running_ = true;
            threadMain();
            running_ = false;
        }
        closeStream();
        if (comOk) CoUninitialize();
    });
    while (!done.load()) Sleep(1);
    if (!ok) {
        if (th_.joinable()) th_.join();
        err = openErr;
        return false;
    }
    return true;
}

void WasapiLoopback::stop() {
    stop_ = true;
    if (th_.joinable()) th_.join();
    running_ = false;
}

bool WasapiLoopback::openStream(std::string& err) {
    Impl& I = *impl_;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void**>(&I.enumerator));
    if (FAILED(hr)) {
        err = "Audio-Geräteliste nicht verfügbar (CoCreateInstance)";
        return false;
    }
    hr = I.enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &I.device);
    if (FAILED(hr)) {
        err = "Kein Standard-Wiedergabegerät gefunden";
        return false;
    }
    // Gerätename lesen (nur für die Anzeige)
    IPropertyStore* props = nullptr;
    if (SUCCEEDED(I.device->OpenPropertyStore(STGM_READ, &props)) && props) {
        PROPVARIANT v;
        PropVariantInit(&v);
        if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR) device_ = wideToUtf8(v.pwszVal);
        PropVariantClear(&v);
        props->Release();
    }
    hr = I.device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&I.client));
    if (FAILED(hr)) {
        err = "Audio-Client lässt sich nicht aktivieren";
        return false;
    }
    hr = I.client->GetMixFormat(&I.mix);
    if (FAILED(hr) || !I.mix) {
        err = "Mischformat des Geräts nicht lesbar";
        return false;
    }
    sr_ = I.mix->nSamplesPerSec;
    ch_ = I.mix->nChannels;
    I.bits = I.mix->wBitsPerSample;
    I.isFloat = I.mix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    if (I.mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const WAVEFORMATEXTENSIBLE* ex = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(I.mix);
        I.isFloat = IsEqualGUID(ex->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) != 0;
    }
    if (!I.isFloat && I.bits != 16 && I.bits != 32) {
        err = "Unerwartetes Geräteformat (" + std::to_string(I.bits) + " Bit)";
        return false;
    }

    // 200 ms Puffer: groß genug, damit kein Paket verloren geht, klein genug für kurze Wege
    hr = I.client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, I.mix, nullptr);
    if (FAILED(hr)) {
        if (hr == AUDCLNT_E_DEVICE_IN_USE)
            err = "Das Gerät ist von einem anderen Programm exklusiv belegt (Exclusive Mode). "
                  "Dann liefert der Mixer kein Signal.";
        else
            err = "Loopback-Aufnahme lässt sich nicht einrichten (HRESULT 0x" + std::to_string(static_cast<unsigned>(hr)) + ")";
        return false;
    }
    hr = I.client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&I.capture));
    if (FAILED(hr)) {
        err = "Aufnahme-Dienst nicht verfügbar";
        return false;
    }
    hr = I.client->Start();
    if (FAILED(hr)) {
        err = "Aufnahme lässt sich nicht starten";
        return false;
    }
    I.mono.resize(static_cast<size_t>(sr_));  // reicht für 1 s
    I.zeros.assign(static_cast<size_t>(sr_ / 50.0) + 1u, 0.0f);
    if (onFormat) onFormat(sr_, ch_);
    if (onStatus)
        onStatus("Loopback: " + device_ + " – " + std::to_string(static_cast<int>(sr_)) + " Hz, " + std::to_string(ch_) +
                 " Kanäle, " + (I.isFloat ? "Gleitkomma" : std::to_string(I.bits) + " Bit"));
    return true;
}

void WasapiLoopback::closeStream() {
    if (!impl_) return;
    Impl& I = *impl_;
    if (I.client) I.client->Stop();
    if (I.capture) { I.capture->Release(); I.capture = nullptr; }
    if (I.mix) { CoTaskMemFree(I.mix); I.mix = nullptr; }
    if (I.client) { I.client->Release(); I.client = nullptr; }
    if (I.device) { I.device->Release(); I.device = nullptr; }
    if (I.enumerator) { I.enumerator->Release(); I.enumerator = nullptr; }
}

void WasapiLoopback::threadMain() {
    Impl& I = *impl_;
    // Echtzeit-Priorität für den Aufnahme- und Analyse-Thread
    DWORD taskIndex = 0;
    HANDLE mm = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);

    double lastDataMs = nowMs();
    const double freq = qpcFreq();

    while (!stop_.load()) {
        UINT32 packet = 0;
        HRESULT hr = I.capture->GetNextPacketSize(&packet);
        if (FAILED(hr)) {
            if (onStatus) onStatus("Aufnahme unterbrochen – Stream wird neu geöffnet (Gerätewechsel?)");
            closeStream();
            std::string err;
            if (!openStream(err)) {
                if (onStatus) onStatus("Neu öffnen fehlgeschlagen: " + err);
                break;
            }
            lastDataMs = nowMs();
            continue;
        }
        if (packet == 0) {
            // Stille: es kommen keine Pakete. Zeitachse mit Nullwerten weiterführen,
            // damit Schwungrad und MIDI-Clock weiterlaufen.
            const double now = nowMs();
            // Kleiner Sicherheitsabstand (8 ms): so wird nie Stille eingeschoben, die
            // gleich darauf doch noch als echtes Paket kommt.
            if (now - lastDataMs > 25.0) {
                int frames = static_cast<int>((now - lastDataMs - 8.0) / 1000.0 * sr_);
                frames = std::min(frames, static_cast<int>(I.zeros.size()));
                if (frames > 0) {
                    if (onAudio) onAudio(I.zeros.data(), frames, 0.0);
                    lastDataMs += frames / sr_ * 1000.0;
                    level_ = 0.0;
                }
            }
            Sleep(3);
            continue;
        }

        while (packet > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            UINT64 devPos = 0, qpcPos = 0;
            hr = I.capture->GetBuffer(&data, &frames, &flags, &devPos, &qpcPos);
            if (FAILED(hr) || frames == 0) break;

            if (I.mono.size() < frames) I.mono.resize(frames);
            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
            double peak = 0.0;
            if (silent || !data) {
                std::fill(I.mono.begin(), I.mono.begin() + frames, 0.0f);
            } else if (I.isFloat) {
                const float* f = reinterpret_cast<const float*>(data);
                for (UINT32 i = 0; i < frames; ++i) {
                    const float a = f[i * static_cast<UINT32>(ch_)];
                    const float b = ch_ > 1 ? f[i * static_cast<UINT32>(ch_) + 1] : a;
                    I.mono[i] = (a + b) * 0.5f;
                    peak = std::max(peak, static_cast<double>(std::fabs(I.mono[i])));
                }
            } else if (I.bits == 16) {
                const int16_t* s = reinterpret_cast<const int16_t*>(data);
                for (UINT32 i = 0; i < frames; ++i) {
                    const float a = s[i * static_cast<UINT32>(ch_)] / 32768.0f;
                    const float b = ch_ > 1 ? s[i * static_cast<UINT32>(ch_) + 1] / 32768.0f : a;
                    I.mono[i] = (a + b) * 0.5f;
                    peak = std::max(peak, static_cast<double>(std::fabs(I.mono[i])));
                }
            } else {
                const int32_t* s = reinterpret_cast<const int32_t*>(data);
                for (UINT32 i = 0; i < frames; ++i) {
                    const float a = static_cast<float>(s[i * static_cast<UINT32>(ch_)] / 2147483648.0);
                    const float b = ch_ > 1 ? static_cast<float>(s[i * static_cast<UINT32>(ch_) + 1] / 2147483648.0) : a;
                    I.mono[i] = (a + b) * 0.5f;
                    peak = std::max(peak, static_cast<double>(std::fabs(I.mono[i])));
                }
            }
            level_ = peak;

            // Wanduhrzeit des letzten Samples im Block aus dem QPC-Zeitstempel des Pakets
            double wallLast = 0.0;
            if (qpcPos > 0) wallLast = static_cast<double>(qpcPos) / 10000.0 + frames / sr_ * 1000.0;
            if (onAudio) onAudio(I.mono.data(), static_cast<int>(frames), wallLast);
            lastDataMs = nowMs();
            (void)devPos;
            (void)freq;

            I.capture->ReleaseBuffer(frames);
            if (FAILED(I.capture->GetNextPacketSize(&packet))) break;
        }
        Sleep(1);
    }

    if (mm) AvRevertMmThreadCharacteristics(mm);
}

}  // namespace bb
