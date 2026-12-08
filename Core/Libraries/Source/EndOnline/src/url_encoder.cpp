#include "end_online/url_encoder.h"

namespace end_online {

    namespace {

        int hexValue(char character) {
            if (character >= '0' && character <= '9') {
                return character - '0';
            }
            if (character >= 'a' && character <= 'f') {
                return character - 'a' + 10;
            }
            if (character >= 'A' && character <= 'F') {
                return character - 'A' + 10;
            }
            return -1;
        }

    }

    std::string UrlEncoder::encode(std::string_view text) const {
        constexpr std::string_view digits = "0123456789ABCDEF";
        std::string encoded;
        for (const char character : text) {
            const bool unreserved = (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
                                    (character >= '0' && character <= '9') || character == '-' || character == '.' ||
                                    character == '_' || character == '~';
            if (unreserved) {
                encoded.push_back(character);
            } else {
                const auto byte = static_cast<unsigned char>(character);
                encoded.push_back('%');
                encoded.push_back(digits.at(byte >> 4));
                encoded.push_back(digits.at(byte & 15));
            }
        }
        return encoded;
    }

    std::optional<std::string> UrlEncoder::decode(std::string_view text) const {
        std::string decoded;
        for (std::size_t index = 0; index < text.size(); ++index) {
            if (text.at(index) != '%') {
                decoded.push_back(text.at(index));
                continue;
            }
            if (index + 2 >= text.size()) {
                return std::nullopt;
            }
            const int high = hexValue(text.at(index + 1));
            const int low = hexValue(text.at(index + 2));
            if (high < 0 || low < 0) {
                return std::nullopt;
            }
            decoded.push_back(static_cast<char>(high * 16 + low));
            index += 2;
        }
        return decoded;
    }

}
