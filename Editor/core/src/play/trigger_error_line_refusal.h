#pragma once

#include <string>

namespace end_editor {

    // Why a line of a game's output is not a TRIGGER_ERROR line that reads: not one at all, or one
    // that is cut or malformed (a log can hold anything; such a line is skipped).
    struct TriggerErrorLineRefusal {
        std::string reason;

        bool operator==(const TriggerErrorLineRefusal&) const = default;
    };
}
