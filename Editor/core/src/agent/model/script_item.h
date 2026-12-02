#pragma once

#include "agent/model/script_entry.h"
#include "agent/model/script_group.h"

#include <variant>

namespace end_editor::agent {

    // A top-level item of a player's scripts: a script, or a group with its scripts.
    using ScriptItem = std::variant<ScriptEntry, ScriptGroup>;
}
