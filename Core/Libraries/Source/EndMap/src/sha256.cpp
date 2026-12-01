#include "end_map/sha256.h"

namespace end_map {

    namespace {
        constexpr std::array<std::uint32_t, 64> roundConstants{
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

        constexpr std::uint32_t rotateRight(std::uint32_t value, int count) {
            return (value >> count) | (value << (32 - count));
        }
    }

    void Sha256::add(std::string_view bytes) {
        for (const char character: bytes) {
            this->block.at(this->blockLength) = std::uint8_t(character);
            ++this->blockLength;
            if (this->blockLength == this->block.size()) {
                this->compressBlock();
                this->blockLength = 0;
            }
        }
        this->totalLength += bytes.size();
    }

    Sha256::Digest Sha256::finish() {
        const std::uint64_t bitLength = this->totalLength * 8;
        this->block.at(this->blockLength) = 0x80;
        ++this->blockLength;
        if (this->blockLength > 56) {
            while (this->blockLength < 64) {
                this->block.at(this->blockLength) = 0;
                ++this->blockLength;
            }
            this->compressBlock();
            this->blockLength = 0;
        }
        while (this->blockLength < 56) {
            this->block.at(this->blockLength) = 0;
            ++this->blockLength;
        }
        for (std::size_t index = 0; index < 8; ++index) {
            this->block.at(56 + index) = std::uint8_t(bitLength >> (8 * (7 - index)));
        }
        this->compressBlock();
        this->blockLength = 0;
        Digest digest{};
        for (std::size_t word = 0; word < 8; ++word) {
            for (std::size_t index = 0; index < 4; ++index) {
                digest.at(word * 4 + index) = std::uint8_t(this->state.at(word) >> (8 * (3 - index)));
            }
        }
        return digest;
    }

    void Sha256::compressBlock() {
        std::array<std::uint32_t, 64> schedule{};
        for (std::size_t index = 0; index < 16; ++index) {
            schedule.at(index) = (std::uint32_t(this->block.at(index * 4)) << 24) |
                                 (std::uint32_t(this->block.at(index * 4 + 1)) << 16) |
                                 (std::uint32_t(this->block.at(index * 4 + 2)) << 8) |
                                 std::uint32_t(this->block.at(index * 4 + 3));
        }
        for (std::size_t index = 16; index < 64; ++index) {
            const auto previous15 = schedule.at(index - 15);
            const auto previous2 = schedule.at(index - 2);
            const auto sigma0 = rotateRight(previous15, 7) ^ rotateRight(previous15, 18) ^ (previous15 >> 3);
            const auto sigma1 = rotateRight(previous2, 17) ^ rotateRight(previous2, 19) ^ (previous2 >> 10);
            schedule.at(index) = schedule.at(index - 16) + sigma0 + schedule.at(index - 7) + sigma1;
        }
        auto working = this->state;
        for (std::size_t index = 0; index < 64; ++index) {
            const auto a = working.at(0);
            const auto e = working.at(4);
            const auto sum1 = rotateRight(e, 6) ^ rotateRight(e, 11) ^ rotateRight(e, 25);
            const auto choice = (e & working.at(5)) ^ (~e & working.at(6));
            const auto first = working.at(7) + sum1 + choice + roundConstants.at(index) + schedule.at(index);
            const auto sum0 = rotateRight(a, 2) ^ rotateRight(a, 13) ^ rotateRight(a, 22);
            const auto majority = (a & working.at(1)) ^ (a & working.at(2)) ^ (working.at(1) & working.at(2));
            const auto second = sum0 + majority;
            working.at(7) = working.at(6);
            working.at(6) = working.at(5);
            working.at(5) = working.at(4);
            working.at(4) = working.at(3) + first;
            working.at(3) = working.at(2);
            working.at(2) = working.at(1);
            working.at(1) = working.at(0);
            working.at(0) = first + second;
        }
        for (std::size_t index = 0; index < 8; ++index) {
            this->state.at(index) += working.at(index);
        }
    }
}
