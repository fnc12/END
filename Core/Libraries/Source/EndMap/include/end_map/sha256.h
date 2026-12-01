#pragma once

// SHA-256 (FIPS 180-4), written for this library so it needs no crypto dependency: bytes in, in
// any number of pieces, then the 32 byte digest.

#include <array>
#include <cstdint>
#include <string_view>

namespace end_map {

    class Sha256 {
      public:
        using Digest = std::array<std::uint8_t, 32>;

        void add(std::string_view bytes);

        // The digest of everything added; the object is spent afterwards.
        Digest finish();

      private:
        void compressBlock();

        std::array<std::uint32_t, 8>
            state{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

        std::array<std::uint8_t, 64> block{};

        std::size_t blockLength = 0;

        std::uint64_t totalLength = 0;
    };
}
