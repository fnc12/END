#pragma once

// A map's identity (END-TRIGGERS-DESIGN.md 7.3): digests of its canonical content stream
// (ContentDigester), not of the file's bytes. crc and size are what the lobby (MC=, MS=), the map
// cache and replay headers carry; sha256 keys the caches and save games.

#include "sha256.h"

#include <cstdint>
#include <string>

namespace end_map {

    struct ContentDigest {
        std::uint32_t crc = 0;

        std::uint64_t size = 0;  // the canonical stream's length in bytes

        Sha256::Digest sha256{};

        bool operator==(const ContentDigest&) const = default;

        // The SHA-256 as 64 lowercase hex digits.
        std::string sha256Hex() const;
    };
}
