#ifdef ARDUINO
#include <sodium.h>
#include "../core/cipher.h"

static const uint8_t *bytes(const std::string &s) { return (const uint8_t *)s.data(); }

std::string cipher_seal(const Key &key, const Nonce &nonce, const std::string &text, const std::string &context) {
    std::string out(text.size() + crypto_aead_chacha20poly1305_ietf_ABYTES, '\0');
    unsigned long long n = 0;
    crypto_aead_chacha20poly1305_ietf_encrypt((uint8_t *)&out[0], &n, bytes(text), text.size(), bytes(context),
                                              context.size(), nullptr, nonce.data(), key.data());
    out.resize(n);
    return out;
}

bool cipher_open(const Key &key, const Nonce &nonce, const std::string &sealed, const std::string &context, std::string &text) {
    if (sealed.size() < crypto_aead_chacha20poly1305_ietf_ABYTES) return false;
    std::string out(sealed.size(), '\0');
    unsigned long long n = 0;
    if (crypto_aead_chacha20poly1305_ietf_decrypt((uint8_t *)&out[0], &n, nullptr, bytes(sealed), sealed.size(),
                                                  bytes(context), context.size(), nonce.data(), key.data()) != 0)
        return false;
    out.resize(n);
    text = out;
    return true;
}

Key hmac_sha256(const Key &key, const std::string &data) {
    Key out;
    crypto_auth_hmacsha256(out.data(), bytes(data), data.size(), key.data());
    return out;
}
#endif
