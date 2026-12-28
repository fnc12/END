#pragma once

// The slot rules and map rules of a map (map_slots, map_rules) as lines of the game's map list cache (MapCache.ini,
// GameClient/MapUtil.h), so the map list knows them without opening the map again. One line per slot, one per rule,
// then a line saying the rules were read (readKey): an END map's entry without it was written by a build that did not
// keep the rules, so the map must be read again.
//
// A slot's value is its columns in MapSlotRow's order, separated by one space:
//   position controller controllerLocked factions factionHidden difficulty difficultyLocked startPositions teams
//   startingObjects startingMoney
// (a line of a build before startingMoney has one column less: it is not read, so the map is read again)
// a rule's value is its key and its value. Flags are yes or no, an empty text is emptyText, and the lists' separator
// (SlotRuleValues::listSeparator, ';', where an INI line's comment starts) is written as cacheListSeparator. The
// values are those SlotRulesChecker accepts: names and numbers without spaces.

#include "map_rule_row.h"
#include "map_slot_row.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_map {

    class SlotRulesCacheText {
      public:
        static constexpr std::string_view slotKey = "mapSlot";

        static constexpr std::string_view ruleKey = "mapRule";

        static constexpr std::string_view readKey = "slotRulesRead";

        static constexpr std::string_view emptyText = "-";

        static constexpr char cacheListSeparator = ',';

        // The lines of a map's entry, each "  <key> = <value>\n": the slots, the rules, then "  slotRulesRead = yes".
        std::string lines(const std::vector<MapSlotRow>& mapSlots, const std::vector<MapRuleRow>& mapRules) const;

        std::string slotValue(const MapSlotRow& mapSlotRow) const;

        // The slot of a value slotValue wrote (the spaces between the columns may be any run of spaces); nothing for
        // another text.
        std::optional<MapSlotRow> readSlot(std::string_view value) const;

        std::string ruleValue(const MapRuleRow& mapRuleRow) const;

        std::optional<MapRuleRow> readRule(std::string_view value) const;

      private:
        std::vector<std::string_view> columns(std::string_view value) const;

        std::string textColumn(std::string_view text) const;

        std::string readTextColumn(std::string_view column) const;

        std::string_view flagColumn(bool flag) const;

        std::optional<bool> readFlagColumn(std::string_view column) const;
    };
}
