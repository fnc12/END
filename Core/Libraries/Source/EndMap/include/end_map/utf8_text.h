#pragma once

// UTF-8 for the library's text columns: the check of a text read from a file, the decoding of
// bytes that should be UTF-8, and the encoding of one character.

#include <cstdint>
#include <string>
#include <string_view>

namespace end_map {

    // Well formed UTF-8 (no overlong forms, no surrogates, at most U+10FFFF) without a zero byte.
    bool isValidUtf8WithoutZero(std::string_view text);

    // The characters of bytes that should be UTF-8. What is not well formed becomes U+FFFD, one
    // for each maximal ill-formed part (the Unicode standard's recommended practice, as browsers
    // decode), so any bytes give a valid text.
    std::u32string decodeUtf8(std::string_view bytes);

    void appendUtf8CodePoint(std::string& text, char32_t codePoint);

    // The next character of a valid text at `offset`, which moves past it.
    char32_t nextUtf8CodePoint(std::string_view text, std::size_t& offset);
}
