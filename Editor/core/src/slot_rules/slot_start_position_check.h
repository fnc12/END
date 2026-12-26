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

#pragma once

#include "slot_rules/map_slot_rules.h"

#include <optional>
#include <string>
#include <string_view>

namespace end_editor {

    // What only the editor can check of a map's slot rules, because it knows the map: that the map has the start
    // positions the slots ask for. Every slot but one of start_positions none takes a start position, so the map
    // needs at least as many; and none may take a start position past the map's last. Lists that are not numbers
    // are left to the END map's checker (end_map::SlotRulesChecker).
    class SlotStartPositionCheck {
      public:
        // Why the map cannot give the slots their start positions, none when it can (or has no slot rules).
        std::optional<std::string> check(const MapSlotRules& mapSlotRules, int mapStartPositions) const;

      private:
        // The largest number of a list of start positions ("1;3"), 0 for one that is not such a list.
        int largestNumber(std::string_view numbers) const;
    };
}
