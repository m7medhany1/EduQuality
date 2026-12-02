// Password hashing (PBKDF2-HMAC-SHA256), tokens and small input helpers. No Drogon dependency.
#pragma once
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace eq {

inline std::string toHex(const unsigned char *d, size_t n) {
    static const char *H = "0123456789abcdef";
    std::string s;
    s.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) {
        s.push_back(H[d[i] >> 4]);
        s.push_back(H[d[i] & 15]);
    }
    return s;
}

inline bool fromHex(const std::string &s, std::vector<unsigned char> &out) {
    if (s.size() % 2) return false;
    out.clear();
    auto val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    for (size_t i = 0; i < s.size(); i += 2) {
        int a = val(s[i]), b = val(s[i + 1]);
        if (a < 0 || b < 0) return false;
        out.push_back(static_cast<unsigned char>(a * 16 + b));
    }
    return true;
}

inline bool safeEqual(const std::string &a, const std::string &b) {
    if (a.size() != b.size() || a.empty()) return false;
    return CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
}

inline std::string randomToken() {
    unsigned char b[16];
    RAND_bytes(b, sizeof b);
    return toHex(b, sizeof b);
}

// Format: pbkdf2$<iterations>$<salt hex>$<hash hex>
inline std::string hashPassword(const std::string &pw) {
    const int iter = 210000;
    unsigned char salt[16], out[32];
    RAND_bytes(salt, sizeof salt);
    PKCS5_PBKDF2_HMAC(pw.c_str(), static_cast<int>(pw.size()), salt, sizeof salt, iter,
                      EVP_sha256(), sizeof out, out);
    return "pbkdf2$" + std::to_string(iter) + "$" + toHex(salt, sizeof salt) + "$" +
           toHex(out, sizeof out);
}

inline bool verifyPassword(const std::string &pw, const std::string &stored) {
    std::vector<std::string> p;
    size_t start = 0, pos;
    while ((pos = stored.find('$', start)) != std::string::npos) {
        p.push_back(stored.substr(start, pos - start));
        start = pos + 1;
    }
    p.push_back(stored.substr(start));
    if (p.size() != 4 || p[0] != "pbkdf2") return false;
    int iter = 0;
    try {
        iter = std::stoi(p[1]);
    } catch (...) {
        return false;
    }
    std::vector<unsigned char> salt, expect;
    if (iter < 1000 || !fromHex(p[2], salt) || !fromHex(p[3], expect) || expect.empty()) return false;
    std::vector<unsigned char> out(expect.size());
    PKCS5_PBKDF2_HMAC(pw.c_str(), static_cast<int>(pw.size()), salt.data(),
                      static_cast<int>(salt.size()), iter, EVP_sha256(),
                      static_cast<int>(out.size()), out.data());
    return CRYPTO_memcmp(out.data(), expect.data(), out.size()) == 0;
}

inline std::string trim(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

inline std::string normEmail(const std::string &s) {
    std::string t = trim(s);
    std::transform(t.begin(), t.end(), t.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return t;
}

inline bool validEmail(const std::string &e) {
    if (e.size() < 5 || e.size() > 254) return false;
    auto at = e.find('@');
    if (at == std::string::npos || at == 0 || at != e.rfind('@')) return false;
    auto dot = e.find('.', at);
    if (dot == std::string::npos || dot == at + 1 || dot + 1 >= e.size()) return false;
    return std::none_of(e.begin(), e.end(), [](unsigned char c) { return std::isspace(c); });
}

inline bool parseId(const std::string &s, long long &out) {
    if (s.empty() || s.size() > 18) return false;
    for (unsigned char c : s)
        if (!std::isdigit(c)) return false;
    out = std::stoll(s);
    return true;
}

}  // namespace eq
