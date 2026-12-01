#pragma once

// The character classes of the text form, and UTF-8 validation.

#include <cstddef>
#include <string_view>

namespace etg {

    constexpr bool isDigit(char character) {
        return character >= '0' && character <= '9';
    }

    constexpr bool isNameStart(char character) {
        return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_';
    }

    constexpr bool isNameCharacter(char character) {
        return isNameStart(character) || isDigit(character);
    }

    // The length of the UTF-8 sequence at text.at(position), 0 when it is not valid UTF-8 (overlong
    // forms, surrogates and values above U+10FFFF included).
    std::size_t utf8SequenceLength(std::string_view text, std::size_t position);
}
