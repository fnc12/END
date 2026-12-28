#pragma once

// What valid map_slots and map_rules are (part of ContentChecker):
// - map_slots: at most SlotRuleValues::maximumSlots rows, positions 0.. without gaps; each column one of its
//   values (SlotRuleValues); factions PlayerTemplate names (letters, digits, '_') without repeats; startPositions
//   and teams numbers in range, strictly increasing; a human slot without a difficulty; a locked difficulty set;
//   a hidden faction from a list of the map's; startingMoney "" or a number from 0 to
//   SlotRuleValues::maximumStartingMoney without leading zeros;
// - across the slots: one slot at least that a human may take, slot 0 among them (the lobbies seat the local player
//   and a network game's host there); no start position that two slots must both take;
//   with the engine's victory, not every slot in the same single team (the game would end as it starts);
// - map_rules: names strictly increasing, each a rule of MapRuleNames (victory, general_powers, radar) with one of its
//   values.
// What needs the map's terrain (as many start positions as the slots ask for) is the map list's to check.

#include "map_content.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class SlotRulesChecker {
      public:
        // The first rule the content's slot rules or map rules break, or nothing.
        std::optional<std::string> check(const MapContent& mapContent) const;

      private:
        std::optional<std::string> checkMapRules(const MapContent& mapContent) const;

        // A known rule with one of its values.
        std::optional<std::string> checkMapRule(const MapRuleRow& mapRuleRow) const;

        std::optional<std::string> checkSlot(const MapSlotRow& mapSlotRow) const;

        std::optional<std::string> checkSlotsTogether(const MapContent& mapContent) const;

        // factions: "" or PlayerTemplate names separated by SlotRuleValues::listSeparator, each once.
        std::optional<std::string> checkFactions(std::string_view factions) const;

        // "" or numbers from 1 to maximum separated by SlotRuleValues::listSeparator, strictly increasing, without
        // leading zeros (one list has one text).
        std::optional<std::string>
        checkNumbers(std::string_view column, std::string_view numbers, std::int64_t maximum) const;

        // "" (the lobby's) or a number from 0 to SlotRuleValues::maximumStartingMoney, without leading zeros.
        std::optional<std::string> checkStartingMoney(std::string_view startingMoney) const;

        bool isVictoryByEngine(const MapContent& mapContent) const;
    };
}
