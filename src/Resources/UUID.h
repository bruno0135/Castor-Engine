#pragma once

#include <cstdint>
#include <string>

namespace Castor {

    using UID = uint64_t;
    inline constexpr UID INVALID_UID = 0;

    class UUID {
    public:
        // Generate a random non-zero 64-bit UUID
        static UID Generate();

        // Deterministic non-zero 64-bit FNV-1a hash from string (useful for path-keyed resources before .meta)
        static UID FromString(const std::string& text);

        // Format UUID as 16-character hexadecimal string
        static std::string ToHexString(UID uid);

        // Parse 16-character (or 0x-prefixed) hexadecimal string into UID
        static UID FromHexString(const std::string& hexStr);
    };

} // namespace Castor
