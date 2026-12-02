#pragma once

#include "agent/model/script_item.h"

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor::agent {

    // A player of the map's SidesList with its scripts and groups (map_script_players).
    struct ScriptPlayer {
        std::int64_t id = 0;
        int side = 0;
        std::string name;
        std::string label;
        std::string displayName;
        std::string faction;
        std::string factionSide;
        bool human = false;
        std::string role;
        std::string hint;
        std::string hintSource;
        int groups = 0;
        int scripts = 0;
        int problems = 0;
        std::vector<ScriptItem> scriptItems;

        bool operator==(const ScriptPlayer&) const = default;
    };
}
