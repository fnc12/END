#include "agent/base64_encoder.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace end_editor::agent {

    std::string Base64Encoder::encode(std::string_view bytes) const {
        constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        out.reserve((bytes.size() + 2) / 3 * 4);
        for (std::size_t position = 0; position < bytes.size(); position += 3) {
            const std::size_t count = std::min<std::size_t>(3, bytes.size() - position);
            std::uint32_t group = 0;
            for (std::size_t k = 0; k < 3; ++k) {
                group = (group << 8) | (k < count ? std::uint8_t(bytes.at(position + k)) : 0u);
            }
            for (std::size_t k = 0; k < 4; ++k) {
                out.push_back(k <= count ? alphabet.at((group >> (18 - 6 * k)) & 0x3F) : '=');
            }
        }
        return out;
    }
}
