#include "Auth/SHA256.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincrypt.h>
#pragma comment(lib, "advapi32.lib")
#endif

#include <random>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <algorithm>

namespace Auth {

#ifdef _WIN32
std::string compute_sha256(const std::string& input) {
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    std::string result = "";

    if (!CryptAcquireContext(&hProv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        return "";
    }

    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
        CryptReleaseContext(hProv, 0);
        return "";
    }

    if (!CryptHashData(hHash, reinterpret_cast<const BYTE*>(input.data()), static_cast<DWORD>(input.size()), 0)) {
        CryptDestroyHash(hHash);
        CryptReleaseContext(hProv, 0);
        return "";
    }

    BYTE hash_bytes[32];
    DWORD hash_len = sizeof(hash_bytes);
    if (CryptGetHashParam(hHash, HP_HASHVAL, hash_bytes, &hash_len, 0)) {
        std::ostringstream oss;
        for (DWORD i = 0; i < hash_len; ++i) {
            oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash_bytes[i]);
        }
        result = oss.str();
    }

    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    return result;
}
#else
// Simple fallback for non-Windows platforms
std::string compute_sha256(const std::string& input) {
    // Basic hash fallback
    std::hash<std::string> hasher;
    size_t h1 = hasher(input);
    size_t h2 = hasher(input + "_salt_db_engine");
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << h1
        << std::hex << std::setw(16) << std::setfill('0') << h2;
    return oss.str();
}
#endif

std::string generate_salt(size_t byte_length) {
    static const char hex_chars[] = "0123456789abcdef";
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<size_t> dis(0, 15);

    std::string salt;
    salt.reserve(byte_length * 2);
    for (size_t i = 0; i < byte_length * 2; ++i) {
        salt += hex_chars[dis(gen)];
    }
    return salt;
}

std::string generate_session_token(size_t byte_length) {
    static const char token_chars[] = "0123456789abcdefABCDEF";
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<size_t> dis(0, sizeof(token_chars) - 2);

    std::string token;
    token.reserve(byte_length);
    for (size_t i = 0; i < byte_length; ++i) {
        token += token_chars[dis(gen)];
    }
    return token;
}

} // namespace Auth
