#pragma once

#include "agent/model/script_summary.h"

#include <cstdint>
#include <optional>
#include <string>

namespace end_editor::agent {

    // A script or a group in the scripts tree, without its lines; a script's summary only for a
    // script.
    struct ScriptEntry {
        std::int64_t id = 0;
        std::string kind;
        std::string name;
        std::string label;
        bool active = true;
        bool subroutine = false;
        std::optional<ScriptSummary> scriptSummary;
        int problems = 0;

        bool operator==(const ScriptEntry&) const = default;
    };
}
