#pragma once

#include "agent/model/group_members.h"
#include "agent/model/script_hint.h"
#include "agent/model/script_sections.h"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace end_editor::agent {

    // GET /map/scripts/<id>: one script with its lines, or one group with its scripts.
    struct ScriptDetail {
        std::int64_t id = 0;
        std::int64_t playerId = 0;
        std::int64_t groupId = 0;
        std::string kind;
        std::string name;
        std::string label;
        std::string comment;
        std::string conditionComment;
        std::string actionComment;
        bool active = true;
        bool oneShot = false;
        bool easy = true;
        bool normal = true;
        bool hard = true;
        bool subroutine = false;
        int delaySeconds = 0;
        std::string problem;
        std::vector<ScriptHint> scriptHints;
        std::variant<ScriptSections, GroupMembers> content;

        bool operator==(const ScriptDetail&) const = default;
    };
}
