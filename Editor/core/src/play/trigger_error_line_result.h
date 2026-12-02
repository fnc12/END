#pragma once

#include "play_trigger_error.h"
#include "trigger_error_line_refusal.h"

#include <variant>

namespace end_editor {

    // What a line of a game's output reads as: an END trigger runtime error, or why not.
    using TriggerErrorLineResult = std::variant<PlayTriggerError, TriggerErrorLineRefusal>;
}
