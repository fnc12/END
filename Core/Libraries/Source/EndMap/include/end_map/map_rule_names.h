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

        // None: no general's points, nothing to buy; the general's level still rises with his experience (a hero
        // map's levels, its INI's Rank blocks).
        static constexpr std::string_view generalPowersOff = "off";

        // Whether the players have the radar from the start (RadarRule): as EA's script action RADAR_FORCE_ENABLE
        // gives it, for every player.
        static constexpr std::string_view radar = "radar";

        // As always (EA's RADAR_REVERT_TO_NORMAL): a player has the radar with a building or a unit that gives it (a
        // Command Center, a radar van); no row says the same.
        static constexpr std::string_view radarNormal = "normal";

        // Every player has the radar from the first frame to the end, with or without such a building (as in Dota).
        static constexpr std::string_view radarOn = "on";
    };
}
