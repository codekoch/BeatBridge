// SHA-1 und Base64 – nur für den WebSocket-Handschlag (RFC 6455).
// Eigene kurze Implementierung, damit die exe ohne externe Bibliothek auskommt.
#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace bb {

std::array<uint8_t, 20> sha1(const std::string& data);
std::string base64(const uint8_t* data, size_t len);

}  // namespace bb
