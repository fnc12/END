#pragma once

// What the parser and the checker report: a kind, where (the line and column in the parsed text), a
// message for people, and for checker errors the trigger it is in.

#include "error_kind.h"
#include "source_span.h"

#include <cstddef>
#include <optional>
#include <string>

namespace etg {

    struct Error {
        ErrorKind errorKind = ErrorKind::unexpectedToken;
        SourceSpan sourceSpan;
        std::string message;
        std::optional<std::size_t> triggerIndex;  // checker: the index in TriggerMap::triggers

        // "3:14: message"
        std::string describe() const;
    };
}
