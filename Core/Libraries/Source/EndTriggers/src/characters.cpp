#include "characters.h"

#include <cstdint>

namespace etg {

    std::size_t utf8SequenceLength(std::string_view text, std::size_t position) {
        const auto byteAt = [text](std::size_t index) {
            return static_cast<unsigned char>(text.at(index));
        };
        const unsigned char first = byteAt(position);
        if (first < 0x80) {
            return 1;
        }
        std::size_t length = 0;
        std::uint32_t codePoint = 0;
        if (first >= 0xC2 && first <= 0xDF) {
            length = 2;
            codePoint = first & 0x1F;
        } else if (first >= 0xE0 && first <= 0xEF) {
            length = 3;
            codePoint = first & 0x0F;
        } else if (first >= 0xF0 && first <= 0xF4) {
            length = 4;
            codePoint = first & 0x07;
        } else {
            return 0;
        }
        if (position + length > text.size()) {
            return 0;
        }
        for (std::size_t offset = 1; offset < length; ++offset) {
            const unsigned char continuation = byteAt(position + offset);
            if ((continuation & 0xC0) != 0x80) {
                return 0;
            }
            codePoint = (codePoint << 6) | (continuation & 0x3F);
        }
        const bool overlongOrSurrogate =
            length == 3 && (codePoint < 0x800 || (codePoint >= 0xD800 && codePoint <= 0xDFFF));
        const bool overlongOrTooLarge = length == 4 && (codePoint < 0x10000 || codePoint > 0x10FFFF);
        if (overlongOrSurrogate || overlongOrTooLarge) {
            return 0;
        }
        return length;
    }
}
