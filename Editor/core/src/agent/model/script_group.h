#pragma once

#include "agent/model/script_entry.h"

#include <vector>

namespace end_editor::agent {

    // A group of a player's scripts in the tree, with the scripts in it (those a search found).
    struct ScriptGroup {
        ScriptEntry scriptEntry;
        std::vector<ScriptEntry> scriptEntries;

        bool operator==(const ScriptGroup&) const = default;
    };
}
