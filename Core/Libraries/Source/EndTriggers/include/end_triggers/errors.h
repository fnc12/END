#pragma once

// What the text form and the checker report: a kind, where (the line and column in the parsed
// text), a message for people, and for checker errors the trigger it is in.

#include "model.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace etg {

    enum class ErrorKind : std::uint8_t {
        // The text form (parse errors).
        unexpectedCharacter,  // a character no token starts with
        unterminatedText,  // a "text without its closing quote on the line
        invalidEscape,  // a \ other than \" and \\ in a text
        invalidUtf8,  // a text or comment that is not UTF-8
        integerTooLarge,  // an integer literal that does not fit int32
        unexpectedToken,  // the grammar expected something else here
        unsupportedVersion,  // etg <n> with a version this build does not read
        unknownType,  // variable <type>: not a type name
        unknownFunction,  // a call of a function the table does not have
        duplicateFlag,  // trigger ... disabled disabled
        futureSyntax,  // loops, waits, user arrays: not in format version 1
        chainedComparison,  // a < b < c
        tooDeep,  // nesting beyond the limit (untrusted input)
        // The checker (compile errors).
        duplicateName,  // two categories, triggers, variables or initial values with one name
        invalidName,  // an empty name, or a variable name that is not an identifier
        unknownCategory,
        unknownVariable,
        unknownName,  // an area, object type, string label or trigger that does not exist
        typeMismatch,
        wrongArgumentCount,
        wrongKind,  // an action used as a value, a call as an event, ...
        notConstant,  // where a constant is needed (event arguments, initial values)
        outOfRange,  // a constant outside its parameter's or predefined variable's range
        everyTypeNotAllowed,  // unit_type("") where a parameter does not take every type
        wrongKeys,  // keys of a predefined variable (count, types), or keys on a user variable
        readOnly,  // a write to a read-only predefined variable
        missingEventResponse,  // event.unit() in a trigger with an event that does not give it
        notInGame,  // a function or predefined variable the map's game does not have
        notAVariableType,  // a variable of a type that variables cannot have (yet)
        overflow,  // a constant expression that overflows
        divisionByZero,  // a division or remainder by a constant zero
    };

    struct Error {
        ErrorKind kind = ErrorKind::unexpectedToken;
        SourceSpan span;
        std::string message;
        std::optional<std::size_t> trigger;  // checker: the index in TriggerMap::triggers

        // "3:14: message"
        std::string describe() const;
    };
}
