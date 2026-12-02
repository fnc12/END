#pragma once

#include "agent/model/script_reference.h"

#include <vector>

namespace end_editor::agent {

    // What a group holds: its scripts.
    struct GroupMembers {
        std::vector<ScriptReference> scriptReferences;

        bool operator==(const GroupMembers&) const = default;
    };
}
