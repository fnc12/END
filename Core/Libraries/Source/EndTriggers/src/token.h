#pragma once

#include "token_kind.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace etg {

    // A token as the lexer read it.
    struct Token {
        TokenKind tokenKind = TokenKind::end;
        std::string_view source;  // as written
        std::uint32_t line = 1;
        std::uint32_t column = 1;
        std::uint64_t magnitude = 0;  // an integer: its value, saturated above 2^32
        std::string value;  // a text or a comment: decoded
        char next = '\0';  // the character right after the token
    };
}
