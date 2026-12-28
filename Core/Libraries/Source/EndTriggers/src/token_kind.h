#pragma once

#include <cstdint>

namespace etg {

    // The tokens of the text form.
    enum class TokenKind : std::uint8_t {
        end,
        newline,
        name,
        integer,
        decimal,  // 1.5: digits, '.', digits
        text,
        comment,
        leftParenthesis,
        rightParenthesis,
        leftBracket,
        rightBracket,
        leftBrace,
        rightBrace,
        comma,
        semicolon,
        assign,
        plus,
        minus,
        star,
        slash,
        percent,
        wrappingPlus,
        wrappingMinus,
        wrappingStar,
        equal,
        notEqual,
        less,
        lessOrEqual,
        greater,
        greaterOrEqual,
    };
}
