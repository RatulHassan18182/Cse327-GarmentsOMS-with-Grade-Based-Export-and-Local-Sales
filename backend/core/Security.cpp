#include "core/Security.h"

#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

using namespace std;

namespace {
    const int ITERATIONS = 100000;   // how many times to repeat the hash (slows down attackers)
    const int SALT_BYTES = 16;
    const int HASH_BYTES = 32;

    string toHex(const unsigned char* data, size_t length) {
        const char* digits = "0123456789abcdef";
        string text;
        for (size_t i = 0; i < length; ++i) {
            text += digits[data[i] >> 4];
            text += digits[data[i] & 0x0F];
        }
        return text;
    }

    bool fromHex(const string& text, vector<unsigned char>& bytes) {
        if (text.size() % 2 != 0) return false;
        bytes.clear();
        for (size_t i = 0; i < text.size(); i += 2) {
            char pair[3] = {text[i], text[i + 1], '\0'};
            char* end = nullptr;
            long value = strtol(pair, &end, 16);
            if (end != pair + 2) return false;
            bytes.push_back(static_cast<unsigned char>(value));
        }
        return true;
    }

    vector<unsigned char> randomBytes(int count) {
        vector<unsigned char> bytes(count);
        if (RAND_bytes(bytes.data(), count) != 1) throw runtime_error("Random number generator failed");
        return bytes;
    }

    vector<unsigned char> pbkdf2(const string& password, const vector<unsigned char>& salt,
                                      int iterations, size_t length) {
        vector<unsigned char> result(length);
        if (PKCS5_PBKDF2_HMAC(password.c_str(), static_cast<int>(password.size()),
                              salt.data(), static_cast<int>(salt.size()), iterations, EVP_sha256(),
                              static_cast<int>(length), result.data()) != 1) {
            throw runtime_error("Password hashing failed");
        }
        return result;
    }
}

string Security::hashPassword(const string& password) {
    // A random salt makes two equal passwords produce different hashes.
    vector<unsigned char> salt = randomBytes(SALT_BYTES);
    vector<unsigned char> hash = pbkdf2(password, salt, ITERATIONS, HASH_BYTES);
    return "pbkdf2_sha256$" + to_string(ITERATIONS) + "$" +
           toHex(salt.data(), salt.size()) + "$" + toHex(hash.data(), hash.size());
}

bool Security::verifyPassword(const string& password, const string& storedHash) {
    vector<string> parts;
    stringstream stream(storedHash);
    string part;
    while (getline(stream, part, '$')) parts.push_back(part);
    if (parts.size() != 4 || parts[0] != "pbkdf2_sha256") return false;

    int iterations = atoi(parts[1].c_str());
    vector<unsigned char> salt, expected;
    if (iterations <= 0 || !fromHex(parts[2], salt) || !fromHex(parts[3], expected) || expected.empty()) {
        return false;
    }

    // CRYPTO_memcmp takes the same time whether the first or last byte differs,
    // so attackers can't learn anything from how long the check takes.
    vector<unsigned char> actual = pbkdf2(password, salt, iterations, expected.size());
    return CRYPTO_memcmp(actual.data(), expected.data(), expected.size()) == 0;
}

string Security::newSessionToken() {
    vector<unsigned char> bytes = randomBytes(32);
    return toHex(bytes.data(), bytes.size());
}

string Security::newVerificationCode() {
    vector<unsigned char> bytes = randomBytes(4);
    unsigned long number = (bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
    string code = to_string(number % 1000000);
    return string(6 - code.size(), '0') + code;
}

string Security::sha256(const string& text) {
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    if (EVP_Digest(text.data(), text.size(), digest, &length, EVP_sha256(), nullptr) != 1) {
        throw runtime_error("SHA-256 failed");
    }
    return toHex(digest, length);
}
