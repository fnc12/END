#pragma once

#include <string>

namespace end_editor::agent {

    // What the game does with a player, a script or the map's scripts, in plain words, and where the
    // engine does it.
    struct ScriptHint {
        std::string topic;
        std::string text;
        std::string source;

        bool operator==(const ScriptHint&) const = default;
    };
}
