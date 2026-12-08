#include "end_online/base64_url_encoder.h"

#include <cstdint>

namespace end_online {

    std::string Base64UrlEncoder::encode(std::string_view bytes) const {
        constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        std::string text;
        std::uint32_t group = 0;
        int bits = 0;
        for (const char byte : bytes) {
            group = (group << 8) | static_cast<std::uint8_t>(byte);
            bits += 8;
            while (bits >= 6) {
                bits -= 6;
                text.push_back(alphabet.at((group >> bits) & 63));
            }
        }
        if (bits > 0) {
            text.push_back(alphabet.at((group << (6 - bits)) & 63));
        }
        return text;
    }

}
