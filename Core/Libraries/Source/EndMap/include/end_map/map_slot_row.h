#pragma once

// map_slots: the slot rules of a map, one row per lobby slot the map has (its lobby shows exactly these slots, in
// position order). A map without rows has the lobby's usual slots. The values are text, as the map file keeps them;
// SlotRulesChecker says which ones are valid (SlotRuleValues lists them).

#include <cstdint>
#include <string>

namespace end_map {

    struct MapSlotRow {
        // The slot, 0.. without gaps.
        std::int64_t position = 0;

        // SlotRuleValues: human, computer, map (a computer player its map's triggers drive, with no skirmish brain) or
        // any (open, closed, a human or a skirmish computer, as the lobby has always offered).
        std::string controller;

        // The lobby does not let the controller change.
        bool controllerLocked = false;

        // The factions offered, PlayerTemplate names separated by ';' ("FactionAmerica;FactionChina"); "" the
        // lobby's usual list.
        std::string factions;

        // The map sets the faction (one of factions) and the lobby does not show it.
        bool factionHidden = false;

        // SlotRuleValues: easy, medium or hard, the default difficulty of a computer slot; "" the lobby's default.
        std::string difficulty;

        // The lobby does not let the difficulty change.
        bool difficultyLocked = false;

        // The start positions the slot may take, numbers from 1 separated by ';' in increasing order ("1;2"); "" any;
        // SlotRuleValues::noStartPosition for a slot that starts at none.
        std::string startPositions;

        // The teams offered, numbers from 1 separated by ';' in increasing order ("1;2"); "" any, "no team" included.
        std::string teams;

        // SlotRuleValues: faction (the faction's starting buildings and units, as always) or none.
        std::string startingObjects;

        // The money the slot's player starts with, a decimal number from 0 to SlotRuleValues::maximumStartingMoney
        // ("0", "5000"); "" the lobby's. Format version 4 and above
        // (FormatVersionRule::startingMoneyAndGeneralPowersVersion): a slot of a version 3 file has "".
        std::string startingMoney;

        bool operator==(const MapSlotRow&) const = default;
    };
}
