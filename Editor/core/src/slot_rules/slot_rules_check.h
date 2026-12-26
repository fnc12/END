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
#include "slot_rules/slot_start_position_check.h"

#include "end_map/slot_rules_checker.h"

#include <string>

namespace end_editor {

    // Whether the game can play a map's slot rules: the END map's own check (end_map::SlotRulesChecker, what writing
    // the file refuses), then the map's start positions (SlotStartPositionCheck). What the store shows while the
    // rules are made, and what Save refuses them with.
    class SlotRulesCheck {
      public:
        // Why not, "" when it can (or the map has no slot rules).
        std::string problem(const MapSlotRules& mapSlotRules, int mapStartPositions) const;

      private:
        end_map::SlotRulesChecker slotRulesChecker;
        SlotStartPositionCheck slotStartPositionCheck;
    };
}
