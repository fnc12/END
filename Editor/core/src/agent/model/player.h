#pragma once

#include <string>

namespace end_editor::agent {

    // A player of the open map (map_players): GET /map/players.
    struct Player {
        std::string name;
        std::string displayName;
        std::string team;
        bool neutral = false;
        int start = 0;

        bool operator==(const Player&) const = default;
    };
}
