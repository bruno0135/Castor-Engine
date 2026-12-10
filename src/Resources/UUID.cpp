#include "Resources/UUID.h"
#include <format>
#include <random>
#include <sstream>

namespace Castor {

    UID UUID::Generate() {
        static std::random_device rd;
        static std::mt19937_64 generator(
            (static_cast<uint64_t>(rd()) << 32) ^ static_cast<uint64_t>(rd())
        );
        static std::uniform_int_distribution<UID> distribution(1, UINT64_MAX);

        UID id = distribution(generator);
        return (id == INVALID_UID) ? 1 : id;
    }

    UID UUID::FromString(const std::string& text) {
        if (text.empty()) return INVALID_UID;

        // 64-bit FNV-1a hash
        uint64_t hash = 14695981039346656037ULL;
        for (unsigned char c : text) {
            hash ^= static_cast<uint64_t>(c);
            hash *= 1099511628211ULL;
        }
        return (hash == INVALID_UID) ? 1 : hash;
    }

    std::string UUID::ToHexString(UID uid) {
        return std::format("{:016X}", uid);
    }

    UID UUID::FromHexString(const std::string& hexStr) {
        if (hexStr.empty()) return INVALID_UID;
        try {
            size_t idx = 0;
            UID value = std::stoull(hexStr, &idx, 16);
            return value;
        } catch (...) {
            return INVALID_UID;
        }
    }

} // namespace Castor
