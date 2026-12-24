#include <openssl/evp.h>
#include <openssl/hmac.h>
#include "core/cipher.h"

static constexpr int TAG = 16;
static const uint8_t *bytes(const std::string &s) { return (const uint8_t *)s.data(); }

std::string cipher_seal(const Key &key, const Nonce &nonce, const std::string &text, const std::string &context) {
    std::string out(text.size() + TAG, '\0');
    uint8_t *to = (uint8_t *)&out[0];
    int n = 0, more = 0;
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    const bool ok = EVP_EncryptInit_ex(c, EVP_chacha20_poly1305(), nullptr, key.data(), nonce.data()) == 1 &&
                    EVP_EncryptUpdate(c, nullptr, &n, bytes(context), (int)context.size()) == 1 &&
                    EVP_EncryptUpdate(c, to, &n, bytes(text), (int)text.size()) == 1 &&
                    EVP_EncryptFinal_ex(c, to + n, &more) == 1 &&
                    EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_GET_TAG, TAG, to + text.size()) == 1;
    EVP_CIPHER_CTX_free(c);
    return ok ? out : "";
}

bool cipher_open(const Key &key, const Nonce &nonce, const std::string &sealed, const std::string &context, std::string &text) {
    if (sealed.size() < (size_t)TAG) return false;
    const size_t size = sealed.size() - TAG;
    std::string out(size + 1, '\0'), tag = sealed.substr(size);
    int n = 0, more = 0;
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    const bool ok = EVP_DecryptInit_ex(c, EVP_chacha20_poly1305(), nullptr, key.data(), nonce.data()) == 1 &&
                    EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_TAG, TAG, &tag[0]) == 1 &&
                    EVP_DecryptUpdate(c, nullptr, &n, bytes(context), (int)context.size()) == 1 &&
                    EVP_DecryptUpdate(c, (uint8_t *)&out[0], &n, bytes(sealed), (int)size) == 1 &&
                    EVP_DecryptFinal_ex(c, (uint8_t *)&out[0] + n, &more) == 1;  // checks the tag
    EVP_CIPHER_CTX_free(c);
    if (!ok) return false;
    out.resize(size);
    text = out;
    return true;
}

Key hmac_sha256(const Key &key, const std::string &data) {
    Key out;
    unsigned n = 0;
    HMAC(EVP_sha256(), key.data(), (int)key.size(), bytes(data), data.size(), out.data(), &n);
    return out;
}
