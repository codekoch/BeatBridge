// Kleiner HTTP- und WebSocket-Server auf 127.0.0.1 (Winsock, ohne externe Bibliothek).
//
// Zweck: Die exe liefert die vorhandene Seite web/beat-visualizer.html aus (damit
// gelten die Regeln einer http-Seite und nicht die Einschränkungen von file://)
// und schickt den Analysezustand per WebSocket an die Seite.
//
// Es wird ausschließlich an 127.0.0.1 gebunden, also nur vom eigenen Rechner
// erreichbar.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace bb {

class WsServer {
public:
    ~WsServer();

    bool start(int port, const std::string& webDir, std::string& err);

    // Inhalt, der ausgeliefert wird, wenn die Datei nicht auf der Platte liegt.
    // Damit kommt die Seite aus der exe selbst und es ist nur eine Datei zu verteilen.
    void addEmbedded(const std::string& path, const unsigned char* data, unsigned long len);
    void stop();

    // verwerfbar: Nachricht ueberspringen, wenn der Sendepuffer eines Clients voll ist.
    // Fuer den Zustand (70-mal je Sekunde) richtig, fuer die Portliste nicht.
    void broadcast(const std::string& text, bool verwerfbar = false);
    int clientCount() const { return clients_.load(); }
    int port() const { return port_; }

    std::function<void(const std::string&)> onMessage;  // Text von der Seite (Befehl)
    std::function<void(const std::string&)> onStatus;

private:
    struct Conn;
    void acceptLoop();
    void clientLoop(std::shared_ptr<Conn> c);
    bool handleHttp(std::shared_ptr<Conn> c, const std::string& req);

    std::thread accept_;
    std::vector<std::shared_ptr<Conn>> conns_;
    mutable std::mutex mtx_;
    std::atomic<bool> stop_{false};
    std::atomic<int> clients_{0};
    uintptr_t listen_ = static_cast<uintptr_t>(~0ull);
    int port_ = 0;
    std::string webDir_;
    struct Eingebettet {
        std::string path;
        const unsigned char* data;
        unsigned long len;
    };
    std::vector<Eingebettet> embedded_;
};

}  // namespace bb
