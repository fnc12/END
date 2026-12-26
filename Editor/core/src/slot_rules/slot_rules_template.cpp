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

#include "slot_rules/slot_rules_template.h"

#include "end_map/map_rule_names.h"
#include "end_map/slot_rule_values.h"

namespace end_editor {

    MapSlotRules SlotRulesTemplate::triggerArmies() const {
        using end_map::SlotRuleValues;
        MapSlotRules mapSlotRules;
        end_map::MapSlotRow humanSlotRow;
        humanSlotRow.position = 0;
        humanSlotRow.controller = std::string(SlotRuleValues::humanController);
        humanSlotRow.controllerLocked = true;
        humanSlotRow.factions = "FactionAmerica";
        humanSlotRow.factionHidden = true;
        humanSlotRow.startPositions = std::string(SlotRuleValues::noStartPosition);
        humanSlotRow.teams = "1;2";
        humanSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
        mapSlotRules.mapSlots.push_back(std::move(humanSlotRow));
        for (std::int64_t position = 1; position <= 2; ++position) {
            end_map::MapSlotRow computerSlotRow;
            computerSlotRow.position = position;
            computerSlotRow.controller = std::string(SlotRuleValues::mapController);
            computerSlotRow.controllerLocked = true;
            computerSlotRow.factions = "FactionAmerica;FactionChina;FactionGLA";
            computerSlotRow.difficulty = std::string(SlotRuleValues::mediumDifficulty);
            computerSlotRow.startPositions = "1;2";
            computerSlotRow.teams = std::to_string(position);
            computerSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
            mapSlotRules.mapSlots.push_back(std::move(computerSlotRow));
        }
        mapSlotRules.mapRules.push_back(end_map::MapRuleRow{std::string(end_map::MapRuleNames::victory),
                                                            std::string(end_map::MapRuleNames::triggersVictory)});
        return mapSlotRules;
    }
}
