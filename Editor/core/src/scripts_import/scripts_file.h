#pragma once

#include "data_chunk.h"
#include "scripts_file_list.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace end_editor {

    // A script file (.scb) as WorldBuilder's Script dialog writes it (ScriptDialog::OnSave): its name
    // table, PlayerScriptsList (one ScriptList per player), ScriptsPlayers (the players' names, in the
    // order of the lists), ObjectsList, PolygonTriggers, ScriptTeams (team dictionaries) and WaypointsList.
    struct ScriptsFile {
        std::map<std::uint32_t, std::string> names;
        std::vector<ScriptsFileList> lists;
        std::vector<std::string> playerNames;
        std::vector<Dict> teams;
        std::size_t objectCount = 0;
        std::size_t polygonTriggerCount = 0;
        std::size_t waypointLinkCount = 0;
    };
}
