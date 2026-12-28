#pragma once

#include <cstdint>

namespace etg {

    // What went wrong: a parse error of the text form, or a compile error of the checker.
    enum class ErrorKind : std::uint8_t {
        // The text form (parse errors).
        unexpectedCharacter,  // a character no token starts with
        unterminatedText,  // a "text without its closing quote on the line
        invalidEscape,  // a \ other than \" and \\ in a text
        invalidUtf8,  // a text or comment that is not UTF-8
        integerTooLarge,  // an integer literal that does not fit int32
        tooManyDecimals,  // a decimal literal with more than 4 digits after the point
        fixedTooLarge,  // a decimal literal outside -32768.0 .. 32767.9999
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
        everyTypeNotAllowed,  // object_type("") where a parameter does not take every type
        wrongKeys,  // keys of a predefined variable (count, types), or keys on a user variable
        readOnly,  // a write to a read-only predefined variable
        missingEventResponse,  // event.object() in a trigger with an event that does not give it
        notInGame,  // a function or predefined variable the map's game does not have
        notAVariableType,  // a variable of a type that variables cannot have (yet)
        overflow,  // a constant expression that overflows
        divisionByZero,  // a division or remainder by a constant zero
    };
}
