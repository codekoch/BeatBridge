#include "net/ws_server.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "net/sha1_base64.h"

namespace bb {

namespace {

bool wsaInit() {
    static bool ok = [] {
        WSADATA d;
        return WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
    return ok;
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
    return s;
}

std::string headerValue(const std::string& req, const std::string& nameLower) {
    const std::string low = lower(req);
    size_t p = low.find("\n" + nameLower + ":");
    if (p == std::string::npos) return {};
    p = req.find(':', p + 1);
    if (p == std::string::npos) return {};
    size_t e = req.find('\r', p);
    if (e == std::string::npos) e = req.find('\n', p);
    std::string v = req.substr(p + 1, e - p - 1);
    while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.erase(v.begin());
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
    return v;
}

std::string readFile(const std::string& path, bool& ok) {
    ok = false;
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f) return {};
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::string s(static_cast<size_t>(n < 0 ? 0 : n), '\0');
    const size_t got = std::fread(s.data(), 1, s.size(), f);
    s.resize(got);
    std::fclose(f);
    ok = true;
    return s;
}

const char* contentType(const std::string& path) {
    const size_t d = path.find_last_of('.');
    const std::string ext = d == std::string::npos ? "" : lower(path.substr(d));
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".js") return "application/javascript; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".wav") return "audio/wav";
    return "application/octet-stream";
}

}  // namespace

struct WsServer::Conn {
    SOCKET sock = INVALID_SOCKET;
    std::thread th;
    std::atomic<bool> isWs{false};
    std::atomic<bool> dead{false};
    std::mutex sendMtx;

    std::atomic<int> verworfen{0};   // Statusnachrichten in Folge, die nicht rausgingen

    // Ist der Sendepuffer frei? ::send blockiert sonst, und broadcast() laeuft
    // SEQUENZIELL durch alle Verbindungen - ein haengender Client (ein Tab, dessen
    // Socket noch offen ist, dessen Fenster aber voll laeuft) wuerde damit den Versand
    // an alle anderen aufhalten. Gemessen beim Pruefen: Nach mehreren Seitenneuladen
    // zaehlte die exe 6 Clients, und der neue bekam keine einzige Nachricht mehr.
    bool schreibbar() const {
        fd_set w;
        FD_ZERO(&w);
        FD_SET(sock, &w);
        timeval tv{0, 0};            // nicht warten: nur nachsehen
        return ::select(0, nullptr, &w, nullptr, &tv) == 1;
    }
    void sendAll(const char* data, size_t len) {
        size_t off = 0;
        while (off < len) {
            const int n = ::send(sock, data + off, static_cast<int>(len - off), 0);
            if (n <= 0) {
                dead = true;
                return;
            }
            off += static_cast<size_t>(n);
        }
    }
    // verwerfbar: Statusnachrichten gehen 70-mal je Sekunde raus; faellt eine aus,
    // kommt die naechste in 14 ms. Die Portliste dagegen muss ankommen.
    void sendFrame(uint8_t opcode, const char* payload, size_t len, bool verwerfbar = false) {
        std::lock_guard<std::mutex> lk(sendMtx);
        if (verwerfbar && !schreibbar()) {
            // Ein halb gesendeter Frame zerstoert den Stream, also ganz oder gar nicht.
            // Nach rund zwei Sekunden ohne freien Puffer ist der Client aufgegeben.
            if (verworfen.fetch_add(1) > 140) dead = true;
            return;
        }
        verworfen = 0;
        std::string h;
        h.push_back(static_cast<char>(0x80 | opcode));
        if (len < 126) {
            h.push_back(static_cast<char>(len));
        } else if (len < 65536) {
            h.push_back(static_cast<char>(126));
            h.push_back(static_cast<char>((len >> 8) & 0xff));
            h.push_back(static_cast<char>(len & 0xff));
        } else {
            h.push_back(static_cast<char>(127));
            for (int i = 7; i >= 0; --i) h.push_back(static_cast<char>((static_cast<uint64_t>(len) >> (i * 8)) & 0xff));
        }
        sendAll(h.data(), h.size());
        if (len) sendAll(payload, len);
    }
};

WsServer::~WsServer() { stop(); }

bool WsServer::start(int port, const std::string& webDir, std::string& err) {
    if (!wsaInit()) {
        err = "Winsock lässt sich nicht starten";
        return false;
    }
    webDir_ = webDir;
    port_ = port;
    stop_ = false;

    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        err = "Socket lässt sich nicht anlegen";
        return false;
    }
    BOOL yes = TRUE;
    ::setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&yes), sizeof yes);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port));
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);  // nur vom eigenen Rechner erreichbar
    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        ::closesocket(s);
        err = "Port " + std::to_string(port) + " ist belegt. Anderen Port in beatbridge.ini eintragen.";
        return false;
    }
    if (::listen(s, 8) != 0) {
        ::closesocket(s);
        err = "listen() fehlgeschlagen";
        return false;
    }
    listen_ = static_cast<uintptr_t>(s);
    accept_ = std::thread([this] { acceptLoop(); });
    return true;
}

void WsServer::stop() {
    stop_ = true;
    if (listen_ != static_cast<uintptr_t>(~0ull)) {
        ::closesocket(static_cast<SOCKET>(listen_));
        listen_ = static_cast<uintptr_t>(~0ull);
    }
    if (accept_.joinable()) accept_.join();
    std::vector<std::shared_ptr<Conn>> all;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        all.swap(conns_);
    }
    for (auto& c : all) {
        c->dead = true;
        if (c->sock != INVALID_SOCKET) ::closesocket(c->sock);
    }
    for (auto& c : all)
        if (c->th.joinable()) c->th.join();
    clients_ = 0;
}

void WsServer::acceptLoop() {
    while (!stop_.load()) {
        sockaddr_in from{};
        int len = sizeof from;
        const SOCKET cs = ::accept(static_cast<SOCKET>(listen_), reinterpret_cast<sockaddr*>(&from), &len);
        if (cs == INVALID_SOCKET) {
            if (stop_.load()) break;
            Sleep(10);
            continue;
        }
        BOOL nodelay = TRUE;
        ::setsockopt(cs, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof nodelay);
        DWORD tmo = 200;
        ::setsockopt(cs, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tmo), sizeof tmo);

        auto c = std::make_shared<Conn>();
        c->sock = cs;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            // abgeschlossene Verbindungen aufräumen
            for (auto it = conns_.begin(); it != conns_.end();) {
                if ((*it)->dead.load() && (*it)->th.joinable()) {
                    (*it)->th.join();
                    it = conns_.erase(it);
                } else {
                    ++it;
                }
            }
            conns_.push_back(c);
        }
        c->th = std::thread([this, c] { clientLoop(c); });
    }
}

bool WsServer::handleHttp(std::shared_ptr<Conn> c, const std::string& req) {
    // Anfragezeile zerlegen
    const size_t sp1 = req.find(' ');
    const size_t sp2 = req.find(' ', sp1 == std::string::npos ? 0 : sp1 + 1);
    std::string path = (sp1 != std::string::npos && sp2 != std::string::npos) ? req.substr(sp1 + 1, sp2 - sp1 - 1) : "/";
    const size_t q = path.find('?');
    if (q != std::string::npos) path = path.substr(0, q);

    if (path == "/") path = "/beat-visualizer.html";
    if (path.find("..") != std::string::npos) {
        const std::string r = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        c->sendAll(r.data(), r.size());
        return false;
    }

    bool ok = false;
    const std::string file = webDir_ + path;
    std::string body = readFile(file, ok);
    if (!ok) {
        // Nicht auf der Platte: aus der exe selbst liefern
        for (const auto& e : embedded_)
            if (e.path == path) {
                body.assign(reinterpret_cast<const char*>(e.data), e.len);
                ok = true;
                break;
            }
    }
    if (!ok) {
        const std::string msg = "Nicht gefunden: " + path;
        char head[256];
        std::snprintf(head, sizeof head,
                      "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: %zu\r\n"
                      "Connection: close\r\n\r\n",
                      msg.size());
        c->sendAll(head, std::strlen(head));
        c->sendAll(msg.data(), msg.size());
        return false;
    }
    char head[512];
    std::snprintf(head, sizeof head,
                  "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\n"
                  "Connection: close\r\n\r\n",
                  contentType(file), body.size());
    c->sendAll(head, std::strlen(head));
    c->sendAll(body.data(), body.size());
    return false;
}

void WsServer::addEmbedded(const std::string& path, const unsigned char* data, unsigned long len) {
    embedded_.push_back({path, data, len});
}

void WsServer::clientLoop(std::shared_ptr<Conn> c) {
    // HTTP-Kopf lesen
    std::string req;
    char buf[4096];
    while (req.find("\r\n\r\n") == std::string::npos && req.size() < 16384) {
        const int n = ::recv(c->sock, buf, sizeof buf, 0);
        if (n <= 0) {
            if (n < 0 && WSAGetLastError() == WSAETIMEDOUT && !stop_.load()) continue;
            c->dead = true;
            ::closesocket(c->sock);
            c->sock = INVALID_SOCKET;
            return;
        }
        req.append(buf, static_cast<size_t>(n));
    }

    const std::string upgrade = lower(headerValue(req, "upgrade"));
    const std::string key = headerValue(req, "sec-websocket-key");
    if (upgrade.find("websocket") == std::string::npos || key.empty()) {
        handleHttp(c, req);
        c->dead = true;
        ::closesocket(c->sock);
        c->sock = INVALID_SOCKET;
        return;
    }

    // Handschlag nach RFC 6455
    const auto digest = sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
    const std::string accept = base64(digest.data(), digest.size());
    const std::string resp = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                             "Sec-WebSocket-Accept: " + accept + "\r\n\r\n";
    c->sendAll(resp.data(), resp.size());
    c->isWs = true;
    clients_.fetch_add(1);
    if (onStatus) onStatus("Grafik verbunden");

    // Rahmen lesen (nur was gebraucht wird: Text, Ping, Close)
    std::string in;
    while (!stop_.load() && !c->dead.load()) {
        const int n = ::recv(c->sock, buf, sizeof buf, 0);
        if (n == 0) break;
        if (n < 0) {
            if (WSAGetLastError() == WSAETIMEDOUT) continue;
            break;
        }
        in.append(buf, static_cast<size_t>(n));

        for (;;) {
            if (in.size() < 2) break;
            const uint8_t b0 = static_cast<uint8_t>(in[0]), b1 = static_cast<uint8_t>(in[1]);
            const uint8_t opcode = b0 & 0x0f;
            const bool masked = (b1 & 0x80) != 0;
            uint64_t len = b1 & 0x7f;
            size_t pos = 2;
            if (len == 126) {
                if (in.size() < 4) break;
                len = (static_cast<uint64_t>(static_cast<uint8_t>(in[2])) << 8) | static_cast<uint8_t>(in[3]);
                pos = 4;
            } else if (len == 127) {
                if (in.size() < 10) break;
                len = 0;
                for (int i = 0; i < 8; ++i) len = (len << 8) | static_cast<uint8_t>(in[2 + static_cast<size_t>(i)]);
                pos = 10;
            }
            uint8_t mask[4] = {0, 0, 0, 0};
            if (masked) {
                if (in.size() < pos + 4) break;
                for (int i = 0; i < 4; ++i) mask[i] = static_cast<uint8_t>(in[pos + static_cast<size_t>(i)]);
                pos += 4;
            }
            if (len > 1u << 20) {  // unplausibel groß: Verbindung beenden
                c->dead = true;
                break;
            }
            if (in.size() < pos + len) break;
            std::string payload = in.substr(pos, static_cast<size_t>(len));
            if (masked)
                for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<char>(static_cast<uint8_t>(payload[i]) ^ mask[i & 3]);
            in.erase(0, pos + static_cast<size_t>(len));

            if (opcode == 0x8) {  // Close
                c->sendFrame(0x8, nullptr, 0);
                c->dead = true;
                break;
            } else if (opcode == 0x9) {  // Ping
                c->sendFrame(0xA, payload.data(), payload.size());
            } else if (opcode == 0x1 && onMessage) {
                onMessage(payload);
            }
        }
    }

    if (c->isWs.exchange(false)) {
        clients_.fetch_sub(1);
        if (onStatus) onStatus("Grafik getrennt");
    }
    c->dead = true;
    if (c->sock != INVALID_SOCKET) {
        ::closesocket(c->sock);
        c->sock = INVALID_SOCKET;
    }
}

void WsServer::broadcast(const std::string& text, bool verwerfbar) {
    std::vector<std::shared_ptr<Conn>> list;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        list = conns_;
    }
    for (auto& c : list)
        if (c->isWs.load() && !c->dead.load()) c->sendFrame(0x1, text.data(), text.size(), verwerfbar);
}

}  // namespace bb
