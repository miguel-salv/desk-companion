#include "pairing.h"
#include <algorithm>
#include <cctype>
#include <cstring>

// No I, L, O or U, so nothing is easily misread.
static const char LETTERS[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

// Turns bytes into text and back, a few bits per letter.
static std::string to_text(const std::string &data, const char *letters, int bits) {
    std::string out;
    uint32_t hold = 0;
    int have = 0;
    for (unsigned char c : data) {
        hold = hold << 8 | c;
        for (have += 8; have >= bits; have -= bits) out += letters[hold >> (have - bits) & ((1u << bits) - 1)];
    }
    if (have) out += letters[hold << (bits - have) & ((1u << bits) - 1)];
    return out;
}
static bool from_text(const std::string &text, const char *letters, int bits, std::string &data) {
    uint32_t hold = 0;
    int have = 0;
    data.clear();
    for (char c : text) {
        const char *at = c ? strchr(letters, c) : nullptr;
        if (!at) return false;
        hold = hold << bits | (uint32_t)(at - letters);
        if ((have += bits) >= 8) data += (char)(hold >> (have -= 8) & 255);
    }
    return true;
}

static Key master_key(const std::string &secret) {
    Key k = {};
    memcpy(k.data(), secret.data(), std::min(secret.size(), k.size()));
    return hmac_sha256(k, "desk companion pairing 1");
}
static std::string check_letters(const std::string &secret) {
    const Key k = hmac_sha256(master_key(secret), "check");
    return {LETTERS[k[0] & 31], LETTERS[k[1] & 31]};
}

std::string Pairing::make_code(Platform &p) {
    std::string secret(16, '\0');
    p.randomBytes((uint8_t *)&secret[0], secret.size());
    const std::string all = to_text(secret, LETTERS, 5) + check_letters(secret);  // 26 + 2
    std::string out;
    for (size_t i = 0; i < all.size(); i++) out += (i && i % 4 == 0 ? "-" : "") + std::string(1, all[i]);
    return out;
}

bool Pairing::set(const std::string &typed, bool first) {
    std::string clean, secret;
    for (unsigned char c : typed) {
        if (c == '-' || c == ' ') continue;
        c = (unsigned char)toupper(c);
        clean += (char)(c == 'O' ? '0' : c == 'I' || c == 'L' ? '1' : c);
    }
    if (clean.size() != 28 || !from_text(clean.substr(0, 26), LETTERS, 5, secret) || secret.size() != 16 ||
        clean.substr(26) != check_letters(secret))
        return false;
    const Key master = master_key(secret);
    for (int side = 0; side < 2; side++) {
        const std::string name(1, side ? 'B' : 'A');
        const Key box = hmac_sha256(master, "mailbox of " + name);
        box_[side] = to_text(std::string((const char *)box.data(), 18), B64, 6);
        key_[side] = hmac_sha256(master, "written by " + name);
    }
    code_ = typed;
    first_ = first;
    return ready_ = true;
}

std::string Pairing::seal(Platform &p, const std::string &what, const std::string &text) const {
    Nonce nonce;
    p.randomBytes(nonce.data(), nonce.size());
    return to_text(std::string((const char *)nonce.data(), nonce.size()) +
                   cipher_seal(key_[!first_], nonce, text, what), B64, 6);
}

bool Pairing::open(const std::string &what, const std::string &sealed, std::string &text) const {
    std::string raw;
    Nonce nonce;
    if (!from_text(sealed, B64, 6, raw) || raw.size() < nonce.size()) return false;
    memcpy(nonce.data(), raw.data(), nonce.size());
    return cipher_open(key_[first_], nonce, raw.substr(nonce.size()), what, text);
}
