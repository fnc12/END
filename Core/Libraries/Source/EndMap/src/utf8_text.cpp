#include "end_map/utf8_text.h"

namespace end_map {

    bool isValidUtf8WithoutZero(std::string_view text) {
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

    std::u32string decodeUtf8(std::string_view bytes) {
        constexpr char32_t replacementCharacter = 0xFFFD;
        std::u32string characters;
        characters.reserve(bytes.size());
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            const auto first = std::uint8_t(bytes.at(offset));
            if (first < 0x80) {
                characters.push_back(first);
                ++offset;
                continue;
            }
            // The well formed sequences (the Unicode standard, table 3-7): how many continuation
            // bytes follow the lead byte, and the range of the first of them.
            std::size_t continuationCount = 0;
            std::uint8_t firstMinimum = 0x80;
            std::uint8_t firstMaximum = 0xBF;
            if (first >= 0xC2 && first <= 0xDF) {
                continuationCount = 1;
            } else if (first >= 0xE0 && first <= 0xEF) {
                continuationCount = 2;
                if (first == 0xE0) {
                    firstMinimum = 0xA0;
                } else if (first == 0xED) {
                    firstMaximum = 0x9F;
                }
            } else if (first >= 0xF0 && first <= 0xF4) {
                continuationCount = 3;
                if (first == 0xF0) {
                    firstMinimum = 0x90;
                } else if (first == 0xF4) {
                    firstMaximum = 0x8F;
                }
            } else {
                characters.push_back(replacementCharacter);
                ++offset;
                continue;
            }
            char32_t codePoint = first & (0x3F >> continuationCount);
            std::size_t length = 1;
            while (length <= continuationCount && offset + length < bytes.size()) {
                const auto next = std::uint8_t(bytes.at(offset + length));
                const auto minimum = length == 1 ? firstMinimum : std::uint8_t(0x80);
                const auto maximum = length == 1 ? firstMaximum : std::uint8_t(0xBF);
                if (next < minimum || next > maximum) {
                    break;
                }
                codePoint = (codePoint << 6) | (next & 0x3F);
                ++length;
            }
            if (length <= continuationCount) {
                characters.push_back(replacementCharacter);
            } else {
                characters.push_back(codePoint);
            }
            offset += length;
        }
        return characters;
    }

    void appendUtf8CodePoint(std::string& text, char32_t codePoint) {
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

    char32_t nextUtf8CodePoint(std::string_view text, std::size_t& offset) {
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
