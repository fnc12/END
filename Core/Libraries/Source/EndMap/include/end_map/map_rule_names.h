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

        // Whether the players have the general's powers (GeneralPowersRule): general's points, the purchase of the
        // general's powers (sciences) by a human or a computer player.
        static constexpr std::string_view generalPowers = "general_powers";

        // As always: no row says the same.
        static constexpr std::string_view generalPowersOn = "on";

        // None: no general's points, no promotion, nothing to buy.
        static constexpr std::string_view generalPowersOff = "off";
    };
}
