#include "end_map/content_digest.h"

namespace end_map {

    std::string ContentDigest::sha256Hex() const {
        constexpr std::string_view digits = "0123456789abcdef";
        std::string hex;
        hex.reserve(this->sha256.size() * 2);
        for (const auto byte: this->sha256) {
            hex.push_back(digits.at(byte >> 4));
            hex.push_back(digits.at(byte & 0x0F));
        }
        return hex;
    }
}
