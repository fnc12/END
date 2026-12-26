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

#include "slot_rules/commands/slot_rules_edit.h"
#include "slot_rules/map_slot_rules.h"
#include "slot_rules/slot_rules_edit_result.h"

#include <cstdint>
#include <string>

namespace end_editor {

    // Runs one edit of a map's slot rules (map.slots.*, map.rules.*) on them. It refuses only what cannot be done (a
    // slot the map does not have, a ninth slot, a value the slot has already, the template on a map without two
    // start positions); rules the game cannot play yet are kept, because one edit changes one column and the next
    // may make them right. SlotRulesCheck says what is wrong with them, Save refuses them.
    class SlotRulesEditor {
      public:
        // `mapStartPositions`: how many the map has (the template needs two). Done: `mapSlotRules` changed.
        SlotRulesEditResult
        run(const SlotRulesEdit& slotRulesEdit, MapSlotRules& mapSlotRules, int mapStartPositions) const;

      private:
        SlotRulesEditResult add(MapSlotRules& mapSlotRules) const;

        SlotRulesEditResult remove(const DeleteMapSlot& deleteMapSlot, MapSlotRules& mapSlotRules) const;

        SlotRulesEditResult set(const SetMapSlot& setMapSlot, MapSlotRules& mapSlotRules) const;

        SlotRulesEditResult clear(MapSlotRules& mapSlotRules) const;

        SlotRulesEditResult applyTemplate(const ApplySlotTemplate& applySlotTemplate,
                                          MapSlotRules& mapSlotRules,
                                          int mapStartPositions) const;

        SlotRulesEditResult setRule(const SetMapRule& setMapRule, MapSlotRules& mapSlotRules) const;

        // The column's value as map.slots.set writes it ("1" or "0" for a flag).
        std::string valueOf(const end_map::MapSlotRow& mapSlotRow, MapSlotColumn mapSlotColumn) const;

        void setValue(end_map::MapSlotRow& mapSlotRow, MapSlotColumn mapSlotColumn, const std::string& value) const;

        SlotRulesEditResult refused(std::string error) const;

        SlotRulesEditResult done(std::string done) const;
    };
}
