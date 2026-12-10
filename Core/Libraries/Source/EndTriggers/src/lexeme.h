#pragma once

#include "token_kind.h"

#include <cstddef>

namespace etg {

    // A token of the Highlighter's first pass: what the Lexer read, or a piece it could not read.
    struct Lexeme {
        TokenKind tokenKind = TokenKind::end;
        bool unreadable = false;
        std::size_t start = 0;  // UTF-8 bytes into the whole text
        std::size_t length = 0;
        std::size_t line = 0;  // from 0: a name's kind looks only at the tokens of its own line
    };
}
