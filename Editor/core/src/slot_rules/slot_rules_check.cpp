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

#include "slot_rules/slot_rules_check.h"

#include "end_map/map_content.h"

namespace end_editor {

    std::string SlotRulesCheck::problem(const MapSlotRules& mapSlotRules, int mapStartPositions) const {
        end_map::MapContent mapContent;
        mapContent.mapSlots = mapSlotRules.mapSlots;
        mapContent.mapRules = mapSlotRules.mapRules;
        if (auto problem = this->slotRulesChecker.check(mapContent)) {
            return std::move(*problem);
        }
        if (auto problem = this->slotStartPositionCheck.check(mapSlotRules, mapStartPositions)) {
            return std::move(*problem);
        }
        return "";
    }
}
