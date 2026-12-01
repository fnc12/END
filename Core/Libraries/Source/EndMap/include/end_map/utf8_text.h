#pragma once

// UTF-8 for the library's text columns: the check of a text read from a file, and the encoding of
// one character.

#include <cstdint>
#include <string>
#include <string_view>

namespace end_map {

    class Utf8Text {
      public:
        // Well formed UTF-8 (no overlong forms, no surrogates, at most U+10FFFF) without a zero byte.
        static bool isValidWithoutZero(std::string_view text);

        static void appendCodePoint(std::string& text, char32_t codePoint);

        // The next character of a valid text at `offset`, which moves past it.
        static char32_t nextCodePoint(std::string_view text, std::size_t& offset);
    };
}
