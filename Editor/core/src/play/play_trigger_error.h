#pragma once

#include "end_triggers/runtime_error_kind.h"

#include <cstdint>
#include <string>

namespace end_editor {

    // One END trigger runtime error of a test play, as the game reported it in its output (a
    // TRIGGER_ERROR line of play.log, END-TRIGGERS-DESIGN.md 9.9 and 10.3): the frame, the trigger's
    // name ("" for a start value of the variables), the line's path (actions/2/then/0, variables/1,
    // initials/0), where the failing part is in the trigger's own text (1-based line and column, its
    // length), the kind and the message for people.
    struct PlayTriggerError {
        std::uint32_t frame = 0;
        std::string triggerName;
        std::string linePath;
        int line = 0;
        int column = 0;
        int length = 0;
        etg::RuntimeErrorKind runtimeErrorKind = etg::RuntimeErrorKind::overflow;
        std::string message;

        bool operator==(const PlayTriggerError&) const = default;
    };
}
