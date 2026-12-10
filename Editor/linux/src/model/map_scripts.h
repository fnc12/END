#pragma once

#include "storage.h"

#include <vector>

namespace end_editor::client {

    // The open map's scripts as the core wrote them (map_script_players, map_scripts and the hints about the whole
    // map): what the Legacy scripts pane shows, read-only. Read once when the map opens.
    struct MapScripts {
        std::vector<MapScriptPlayerRow> players;
        // Groups and scripts, by player, group and position.
        std::vector<MapScriptRow> nodes;
        std::vector<MapScriptHintRow> hints;

        // "This map has no scripts." (the core's "empty" hint).
        bool isEmpty() const;

        // Scripts, not groups.
        int scriptCount() const;
    };
}
