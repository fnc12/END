#pragma once

// The rules map_rules knows (MapRuleRow) and their values.

#include <string_view>

namespace end_map {

    struct MapRuleNames {
        // Who decides victory and defeat.
        static constexpr std::string_view victory = "victory";

        // The engine: a player with nothing left is defeated (as always).
        static constexpr std::string_view engineVictory = "engine";

        // The map's triggers only.
        static constexpr std::string_view triggersVictory = "triggers";
    };
}
