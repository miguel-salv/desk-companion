// The two building blocks used to keep messages private. Both come from
// well-tested libraries: libsodium on the board, OpenSSL on the Mac.
#pragma once
#include <array>
#include <cstdint>
#include <string>

using Key = std::array<uint8_t, 32>;
using Nonce = std::array<uint8_t, 12>;

// ChaCha20-Poly1305 (RFC 8439). context is checked but not hidden.
std::string cipher_seal(const Key &key, const Nonce &nonce, const std::string &text, const std::string &context);
bool cipher_open(const Key &key, const Nonce &nonce, const std::string &sealed, const std::string &context, std::string &text);

Key hmac_sha256(const Key &key, const std::string &data);
