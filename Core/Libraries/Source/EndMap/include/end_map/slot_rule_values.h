#pragma once

// The values map_slots' text columns take (MapSlotRow).

#include <cstdint>
#include <string_view>

namespace end_map {

    struct SlotRuleValues {
        static constexpr std::string_view humanController = "human";

        static constexpr std::string_view computerController = "computer";

        static constexpr std::string_view mapController = "map";

        static constexpr std::string_view anyController = "any";

        static constexpr std::string_view easyDifficulty = "easy";

        static constexpr std::string_view mediumDifficulty = "medium";

        static constexpr std::string_view hardDifficulty = "hard";

        static constexpr std::string_view noStartPosition = "none";

        static constexpr std::string_view factionStartingObjects = "faction";

        static constexpr std::string_view noStartingObjects = "none";

        // The separator of the lists (factions, startPositions, teams).
        static constexpr char listSeparator = ';';

        // The engine's lobby: 8 slots (MAX_SLOTS), start positions 1 to 8, teams 1 to 4 (MAX_SLOTS / 2).
        static constexpr std::int64_t maximumSlots = 8;

        static constexpr std::int64_t maximumStartPosition = 8;

        static constexpr std::int64_t maximumTeam = 4;

        // The most a slot's player may start with (MapSlotRow::startingMoney): the largest Int, so the engine's
        // money (an unsigned 32 bit number, shown and saved as an Int in places) never overflows.
        static constexpr std::int64_t maximumStartingMoney = 2147483647;
    };
}
