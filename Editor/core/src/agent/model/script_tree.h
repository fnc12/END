#pragma once

#include "agent/model/script_hint.h"
#include "agent/model/script_player.h"

#include <vector>

namespace end_editor::agent {

    // GET /map/scripts: the map's own hints, then its players with their groups and scripts, no
    // lines.
    struct ScriptTree {
        std::vector<ScriptHint> scriptHints;
        std::vector<ScriptPlayer> scriptPlayers;

        bool operator==(const ScriptTree&) const = default;
    };
}
