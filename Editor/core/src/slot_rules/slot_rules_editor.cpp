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

#include "slot_rules/slot_rules_editor.h"

#include "overloaded.h"
#include "slot_rules/map_slot_column_names.h"

#include "end_map/map_rule_names.h"
#include "end_map/slot_rule_values.h"

#include <algorithm>

namespace end_editor {

    SlotRulesEditResult SlotRulesEditor::run(const SlotRulesEdit& slotRulesEdit, MapSlotRules& mapSlotRules) const {
        return std::visit(Overloaded{[&](const AddMapSlot&) {
                                         return this->add(mapSlotRules);
                                     },
                                     [&](const DeleteMapSlot& deleteMapSlot) {
                                         return this->remove(deleteMapSlot, mapSlotRules);
                                     },
                                     [&](const SetMapSlot& setMapSlot) {
                                         return this->set(setMapSlot, mapSlotRules);
                                     },
                                     [&](const ClearMapSlots&) {
                                         return this->clear(mapSlotRules);
                                     },
                                     [&](const SetMapRule& setMapRule) {
                                         return this->setRule(setMapRule, mapSlotRules);
                                     }},
                          slotRulesEdit);
    }

    SlotRulesEditResult SlotRulesEditor::add(MapSlotRules& mapSlotRules) const {
        const auto position = std::int64_t(mapSlotRules.mapSlots.size());
        if (position >= end_map::SlotRuleValues::maximumSlots) {
            return this->refused("the lobby has " + std::to_string(end_map::SlotRuleValues::maximumSlots) +
                                 " slots, the map has them all");
        }
        end_map::MapSlotRow mapSlotRow;
        mapSlotRow.position = position;
        mapSlotRow.controller = std::string(end_map::SlotRuleValues::anyController);
        mapSlotRow.startingObjects = std::string(end_map::SlotRuleValues::factionStartingObjects);
        mapSlotRules.mapSlots.push_back(std::move(mapSlotRow));
        return this->done("Added slot " + std::to_string(position));
    }

    SlotRulesEditResult SlotRulesEditor::remove(const DeleteMapSlot& deleteMapSlot, MapSlotRules& mapSlotRules) const {
        auto& mapSlots = mapSlotRules.mapSlots;
        if (deleteMapSlot.position < 0 || deleteMapSlot.position >= std::int64_t(mapSlots.size())) {
            return this->refused("the map has no slot " + std::to_string(deleteMapSlot.position));
        }
        mapSlots.erase(mapSlots.begin() + deleteMapSlot.position);
        for (std::size_t index = std::size_t(deleteMapSlot.position); index < mapSlots.size(); ++index) {
            mapSlots.at(index).position = std::int64_t(index);
        }
        return this->done("Deleted slot " + std::to_string(deleteMapSlot.position));
    }

    SlotRulesEditResult SlotRulesEditor::set(const SetMapSlot& setMapSlot, MapSlotRules& mapSlotRules) const {
        if (setMapSlot.position < 0 || setMapSlot.position >= std::int64_t(mapSlotRules.mapSlots.size())) {
            return this->refused("the map has no slot " + std::to_string(setMapSlot.position));
        }
        auto& mapSlotRow = mapSlotRules.mapSlots.at(std::size_t(setMapSlot.position));
        const MapSlotColumnNames mapSlotColumnNames;
        const std::string column(mapSlotColumnNames.name(setMapSlot.mapSlotColumn));
        const std::string slot = "slot " + std::to_string(setMapSlot.position);
        if (this->valueOf(mapSlotRow, setMapSlot.mapSlotColumn) == setMapSlot.value) {
            return this->refused(slot + ": " + column + " is " + setMapSlot.value + " already");
        }
        this->setValue(mapSlotRow, setMapSlot.mapSlotColumn, setMapSlot.value);
        return this->done("Slot " + std::to_string(setMapSlot.position) + ": " + column + " = " + setMapSlot.value);
    }

    SlotRulesEditResult SlotRulesEditor::clear(MapSlotRules& mapSlotRules) const {
        if (mapSlotRules == MapSlotRules{}) {
            return this->refused("the map has no slot rules");
        }
        mapSlotRules = MapSlotRules{};
        return this->done("Cleared the slot rules");
    }

    SlotRulesEditResult SlotRulesEditor::setRule(const SetMapRule& setMapRule, MapSlotRules& mapSlotRules) const {
        auto& mapRules = mapSlotRules.mapRules;
        const auto found = std::find_if(mapRules.begin(), mapRules.end(), [&](const end_map::MapRuleRow& mapRuleRow) {
            return mapRuleRow.key == setMapRule.key;
        });
        // A rule's default (victory by the engine, the general's powers on, the radar normal) is no row: what a map without the rule
        // plays by.
        const std::string_view defaultValue = this->defaultRuleValue(setMapRule.key);
        const bool byDefault = setMapRule.value == defaultValue;
        std::string current(defaultValue);
        if (found != mapRules.end()) {
            current = found->value;
        }
        if (current == setMapRule.value) {
            return this->refused(setMapRule.key + " is " + setMapRule.value + " already");
        }
        if (byDefault) {
            mapRules.erase(found);
        } else if (found != mapRules.end()) {
            found->value = setMapRule.value;
        } else {
            const auto at = std::find_if(mapRules.begin(), mapRules.end(), [&](const end_map::MapRuleRow& mapRuleRow) {
                return setMapRule.key < mapRuleRow.key;
            });
            mapRules.insert(at, end_map::MapRuleRow{setMapRule.key, setMapRule.value});
        }
        return this->done("Map rule: " + setMapRule.key + " = " + setMapRule.value);
    }

    std::string SlotRulesEditor::valueOf(const end_map::MapSlotRow& mapSlotRow, MapSlotColumn mapSlotColumn) const {
        const auto flag = [](bool value) {
            return std::string(value ? "1" : "0");
        };
        switch (mapSlotColumn) {
            case MapSlotColumn::controller:
                return mapSlotRow.controller;
            case MapSlotColumn::controllerLocked:
                return flag(mapSlotRow.controllerLocked);
            case MapSlotColumn::factions:
                return mapSlotRow.factions;
            case MapSlotColumn::factionHidden:
                return flag(mapSlotRow.factionHidden);
            case MapSlotColumn::difficulty:
                return mapSlotRow.difficulty;
            case MapSlotColumn::difficultyLocked:
                return flag(mapSlotRow.difficultyLocked);
            case MapSlotColumn::startPositions:
                return mapSlotRow.startPositions;
            case MapSlotColumn::teams:
                return mapSlotRow.teams;
            case MapSlotColumn::startingObjects:
                return mapSlotRow.startingObjects;
            case MapSlotColumn::startingMoney:
                return mapSlotRow.startingMoney;
        }
        return "";
    }

    void SlotRulesEditor::setValue(end_map::MapSlotRow& mapSlotRow,
                                   MapSlotColumn mapSlotColumn,
                                   const std::string& value) const {
        switch (mapSlotColumn) {
            case MapSlotColumn::controller:
                mapSlotRow.controller = value;
                return;
            case MapSlotColumn::controllerLocked:
                mapSlotRow.controllerLocked = value == "1";
                return;
            case MapSlotColumn::factions:
                mapSlotRow.factions = value;
                return;
            case MapSlotColumn::factionHidden:
                mapSlotRow.factionHidden = value == "1";
                return;
            case MapSlotColumn::difficulty:
                mapSlotRow.difficulty = value;
                return;
            case MapSlotColumn::difficultyLocked:
                mapSlotRow.difficultyLocked = value == "1";
                return;
            case MapSlotColumn::startPositions:
                mapSlotRow.startPositions = value;
                return;
            case MapSlotColumn::teams:
                mapSlotRow.teams = value;
                return;
            case MapSlotColumn::startingObjects:
                mapSlotRow.startingObjects = value;
                return;
            case MapSlotColumn::startingMoney:
                mapSlotRow.startingMoney = value;
                return;
        }
    }

    std::string_view SlotRulesEditor::defaultRuleValue(std::string_view key) const {
        if (key == end_map::MapRuleNames::generalPowers) {
            return end_map::MapRuleNames::generalPowersOn;
        }
        if (key == end_map::MapRuleNames::radar) {
            return end_map::MapRuleNames::radarNormal;
        }
        return end_map::MapRuleNames::engineVictory;
    }

    SlotRulesEditResult SlotRulesEditor::refused(std::string error) const {
        return SlotRulesEditResult{std::move(error), ""};
    }

    SlotRulesEditResult SlotRulesEditor::done(std::string done) const {
        return SlotRulesEditResult{"", std::move(done)};
    }
}
