#pragma once

#include <optional>
#include <string>

namespace end_editor::agent {

    // An answer that says no ("ok": false): the error code, what is wrong, and the editor's note
    // about a refused command.
    struct Failure {
        std::string error;
        std::optional<std::string> message;
        std::optional<std::string> note;

        bool operator==(const Failure&) const = default;
    };
}
