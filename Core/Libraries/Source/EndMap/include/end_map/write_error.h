#pragma once

// Why EndMapWriter wrote nothing: the content breaks a rule (ContentChecker), SQLite failed, or the
// file could not be written.

#include <string>

namespace end_map {

    struct WriteError {
        std::string message;

        bool operator==(const WriteError&) const = default;
    };
}
