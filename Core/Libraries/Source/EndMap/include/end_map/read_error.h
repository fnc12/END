#pragma once

// A file EndMapReader refused: the kind, for code, and a message for people.

#include "read_error_kind.h"

#include <string>

namespace end_map {

    struct ReadError {
        ReadErrorKind readErrorKind = ReadErrorKind::corrupt;

        std::string message;

        bool operator==(const ReadError&) const = default;
    };
}
