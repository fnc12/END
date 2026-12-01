#include "end_map/utf8_text.h"

namespace end_map {

    bool Utf8Text::isValidWithoutZero(std::string_view text) {
        std::size_t offset = 0;
        while (offset < text.size()) {
            const auto first = std::uint8_t(text.at(offset));
            if (first == 0) {
                return false;
            }
            std::size_t length = 0;
            char32_t codePoint = 0;
            char32_t smallest = 0;
            if (first < 0x80) {
                ++offset;
                continue;
            }
            if ((first & 0xE0) == 0xC0) {
                length = 2;
                codePoint = first & 0x1F;
                smallest = 0x80;
            } else if ((first & 0xF0) == 0xE0) {
                length = 3;
                codePoint = first & 0x0F;
                smallest = 0x800;
            } else if ((first & 0xF8) == 0xF0) {
                length = 4;
                codePoint = first & 0x07;
                smallest = 0x10000;
            } else {
                return false;
            }
            if (offset + length > text.size()) {
                return false;
            }
            for (std::size_t index = 1; index < length; ++index) {
                const auto next = std::uint8_t(text.at(offset + index));
                if ((next & 0xC0) != 0x80) {
                    return false;
                }
                codePoint = (codePoint << 6) | (next & 0x3F);
            }
            if (codePoint < smallest || codePoint > 0x10FFFF || (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
                return false;
            }
            offset += length;
        }
        return true;
    }

    void Utf8Text::appendCodePoint(std::string& text, char32_t codePoint) {
        if (codePoint < 0x80) {
            text.push_back(char(codePoint));
        } else if (codePoint < 0x800) {
            text.push_back(char(0xC0 | (codePoint >> 6)));
            text.push_back(char(0x80 | (codePoint & 0x3F)));
        } else if (codePoint < 0x10000) {
            text.push_back(char(0xE0 | (codePoint >> 12)));
            text.push_back(char(0x80 | ((codePoint >> 6) & 0x3F)));
            text.push_back(char(0x80 | (codePoint & 0x3F)));
        } else {
            text.push_back(char(0xF0 | (codePoint >> 18)));
            text.push_back(char(0x80 | ((codePoint >> 12) & 0x3F)));
            text.push_back(char(0x80 | ((codePoint >> 6) & 0x3F)));
            text.push_back(char(0x80 | (codePoint & 0x3F)));
        }
    }

    char32_t Utf8Text::nextCodePoint(std::string_view text, std::size_t& offset) {
        const auto first = std::uint8_t(text.at(offset));
        std::size_t length = 1;
        char32_t codePoint = first;
        if ((first & 0xE0) == 0xC0) {
            length = 2;
            codePoint = first & 0x1F;
        } else if ((first & 0xF0) == 0xE0) {
            length = 3;
            codePoint = first & 0x0F;
        } else if ((first & 0xF8) == 0xF0) {
            length = 4;
            codePoint = first & 0x07;
        }
        for (std::size_t index = 1; index < length && offset + index < text.size(); ++index) {
            codePoint = (codePoint << 6) | (std::uint8_t(text.at(offset + index)) & 0x3F);
        }
        offset += length;
        return codePoint;
    }
}
