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

// The open map's slot rules in the editor (slot_rules/): the map.slots.* and map.rules.* commands, one undo step each
// through the map's LayerFiles, and the store the clients and the agent server read (map_slot_rules, map_rules,
// map_slot_rules_check), published with the map's properties.
#include "editor_core.h"

#include "slot_rules/slot_rules_check.h"
#include "slot_rules/slot_rules_editor.h"

namespace end_editor {

    std::string EditorCore::accept(SlotRulesEdit&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "Open a map first: slot rules belong to a map");
        }
        this->queueBeforeModelLoading(EditSlotRules{std::move(command)});
        return "";
    }

    void EditorCore::runEditSlotRules(const SlotRulesEdit& edit) {
        if (!this->document) {
            return;
        }
        auto before = this->layer.state();
        auto mapSlotRules = before.mapSlotRules;
        const SlotRulesEditor slotRulesEditor;
        const auto result = slotRulesEditor.run(edit, mapSlotRules, this->openMapStartPositions());
        const bool refused = !result.error.empty();
        std::string message = result.done;
        if (refused) {
            message = "error: " + result.error;
        } else {
            this->layer.setSlotRules(std::move(mapSlotRules));
            // One step of the map's history: map.undo goes back to the rows as they were.
            this->document->recordLayer(std::move(before), this->layer.state(), result.done);
            this->publishProperties();
        }
        std::string noteKind = "info";
        if (refused) {
            noteKind = "error";
        }
        this->editor.setNote(message, noteKind);
        this->updateMapEditState(message);
        this->publishEditor();
    }

    void EditorCore::publishSlotRules() {
        this->storage->remove_all<end_map::MapSlotRow>();
        this->storage->remove_all<end_map::MapRuleRow>();
        this->storage->remove_all<MapSlotRulesCheckRow>();
        if (!this->document) {
            return;
        }
        const auto& mapSlotRules = this->layer.state().mapSlotRules;
        for (const auto& mapSlotRow: mapSlotRules.mapSlots) {
            this->storage->replace(mapSlotRow);
        }
        for (const auto& mapRuleRow: mapSlotRules.mapRules) {
            this->storage->replace(mapRuleRow);
        }
        const SlotRulesCheck slotRulesCheck;
        MapSlotRulesCheckRow mapSlotRulesCheckRow;
        mapSlotRulesCheckRow.problem = slotRulesCheck.problem(mapSlotRules, this->openMapStartPositions());
        this->storage->replace(mapSlotRulesCheckRow);
    }
}
