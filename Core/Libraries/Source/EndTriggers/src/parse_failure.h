#pragma once

#include "end_triggers/error.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace etg {

    // The first parse error, thrown inside the parser and returned as a value at its boundary.
    struct ParseFailure {
        Error error;
    };

    [[noreturn]] inline void
    failParse(ErrorKind errorKind, std::uint32_t line, std::uint32_t column, std::string message) {
        throw ParseFailure{Error{errorKind, SourceSpan{line, column, 1}, std::move(message), std::nullopt}};
    }
}
