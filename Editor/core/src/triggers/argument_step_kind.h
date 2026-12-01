#pragma once

#include <cstdint>

namespace end_editor {

    // A step from a line or an expression to one of its parts, as a path writes it: a call's
    // "argument/<n>", a predefined variable's "key/<n>", a set line's "variable" and "value", an
    // if's or a condition line's "condition", a binary operation's "left" and "right", a unary
    // operation's "operand".
    enum class ArgumentStepKind : std::uint8_t {
        argument,
        key,
        variable,
        value,
        condition,
        left,
        right,
        operand,
    };
}
