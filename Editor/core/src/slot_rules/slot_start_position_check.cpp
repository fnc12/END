/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "slot_rules/slot_start_position_check.h"

#include "end_map/slot_rule_values.h"

#include <algorithm>
#include <charconv>

namespace end_editor {

    std::optional<std::string> SlotStartPositionCheck::check(const MapSlotRules& mapSlotRules,
                                                             int mapStartPositions) const {
        const auto takesStartPosition = [](const end_map::MapSlotRow& mapSlotRow) {
            return mapSlotRow.startPositions != end_map::SlotRuleValues::noStartPosition;
        };
        const auto takingSlots =
            std::count_if(mapSlotRules.mapSlots.begin(), mapSlotRules.mapSlots.end(), takesStartPosition);
        if (takingSlots > mapStartPositions) {
            return "map_slots: " + std::to_string(takingSlots) + " slots take a start position, the map has " +
                   std::to_string(mapStartPositions);
        }
        for (const auto& mapSlotRow: mapSlotRules.mapSlots) {
            if (!takesStartPosition(mapSlotRow)) {
                continue;
            }
            if (const int largest = this->largestNumber(mapSlotRow.startPositions); largest > mapStartPositions) {
                return "map_slots: slot " + std::to_string(mapSlotRow.position) + " may take start position " +
                       std::to_string(largest) + ", the map has " + std::to_string(mapStartPositions);
            }
        }
        return std::nullopt;
    }

    int SlotStartPositionCheck::largestNumber(std::string_view numbers) const {
        int largest = 0;
        while (!numbers.empty()) {
            const auto separator = numbers.find(end_map::SlotRuleValues::listSeparator);
            const auto number = numbers.substr(0, separator);
            int value = 0;
            const auto end = number.data() + number.size();
            const auto [last, failure] = std::from_chars(number.data(), end, value);
            if (number.empty() || failure != std::errc() || last != end) {
                return 0;
            }
            largest = std::max(largest, value);
            if (separator == std::string_view::npos) {
                break;
            }
            numbers.remove_prefix(separator + 1);
        }
        return largest;
    }
}
