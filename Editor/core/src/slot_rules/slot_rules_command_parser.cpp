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

#include "slot_rules/slot_rules_command_parser.h"

#include "slot_rules/map_slot_column_names.h"

#include "end_map/map_rule_names.h"
#include "end_map/slot_rule_values.h"

#include <charconv>

namespace end_editor {

    bool SlotRulesCommandParser::handles(std::string_view name) const {
        return name.starts_with("map.slots.") || name.starts_with("map.rules.");
    }

    std::variant<SlotRulesEdit, commands::Error>
    SlotRulesCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "map.slots.add") {
            return SlotRulesEdit{AddMapSlot{}};
        }
        if (name == "map.slots.delete") {
            if (arguments[0].empty()) {
                return this->missing(name, "the slot's position");
            }
            const auto position = this->parsePosition(arguments[0]);
            if (!position) {
                return this->bad(name, "a slot's position is a number from 0 to 7");
            }
            return SlotRulesEdit{DeleteMapSlot{*position}};
        }
        if (name == "map.slots.set") {
            return this->parseSetMapSlot(name, arguments);
        }
        if (name == "map.slots.clear") {
            return SlotRulesEdit{ClearMapSlots{}};
        }
        if (name == "map.rules.set") {
            return this->parseSetMapRule(name, arguments);
        }
        return this->error("error:unknown_command", std::string(name) + ": no such command");
    }

    std::variant<SlotRulesEdit, commands::Error>
    SlotRulesCommandParser::parseSetMapSlot(std::string_view name, const commands::CommandArguments& arguments) const {
        if (arguments.size() < 3) {
            return this->missing(name, "<position>\t<column>\t<value>");
        }
        const auto position = this->parsePosition(arguments[0]);
        if (!position) {
            return this->bad(name, "a slot's position is a number from 0 to 7");
        }
        const MapSlotColumnNames mapSlotColumnNames;
        const auto mapSlotColumn = mapSlotColumnNames.column(arguments[1]);
        if (!mapSlotColumn) {
            return this->bad(name,
                             "no column '" + std::string(arguments[1]) +
                                 "': controller, controller_locked, factions, faction_hidden, difficulty, "
                                 "difficulty_locked, start_positions, teams, starting_objects, starting_money");
        }
        const auto value = arguments[2];
        if (const auto problem = this->checkValue(*mapSlotColumn, value); !problem.empty()) {
            return this->bad(name, problem);
        }
        return SlotRulesEdit{SetMapSlot{*position, *mapSlotColumn, std::string(value)}};
    }

    std::variant<SlotRulesEdit, commands::Error>
    SlotRulesCommandParser::parseSetMapRule(std::string_view name, const commands::CommandArguments& arguments) const {
        if (arguments.size() < 2) {
            return this->missing(name, "<rule>\t<value>");
        }
        using end_map::MapRuleNames;
        const auto rule = arguments[0];
        const auto value = arguments[1];
        if (rule == MapRuleNames::victory) {
            if (value != MapRuleNames::engineVictory && value != MapRuleNames::triggersVictory) {
                return this->bad(name, "victory is engine or triggers");
            }
        } else if (rule == MapRuleNames::generalPowers) {
            if (value != MapRuleNames::generalPowersOn && value != MapRuleNames::generalPowersOff) {
                return this->bad(name, "general_powers is on or off");
            }
        } else if (rule == MapRuleNames::radar) {
            if (value != MapRuleNames::radarNormal && value != MapRuleNames::radarOn) {
                return this->bad(name, "radar is normal or on");
            }
        } else {
            return this->bad(name, "no map rule '" + std::string(rule) + "': victory, general_powers, radar");
        }
        return SlotRulesEdit{SetMapRule{std::string(rule), std::string(value)}};
    }

    std::optional<std::int64_t> SlotRulesCommandParser::parsePosition(std::string_view text) const {
        std::int64_t position = 0;
        const auto end = text.data() + text.size();
        const auto [last, failure] = std::from_chars(text.data(), end, position);
        if (text.empty() || failure != std::errc() || last != end || position < 0 ||
            position >= end_map::SlotRuleValues::maximumSlots) {
            return std::nullopt;
        }
        return position;
    }

    std::string SlotRulesCommandParser::checkValue(MapSlotColumn mapSlotColumn, std::string_view value) const {
        using end_map::SlotRuleValues;
        switch (mapSlotColumn) {
            case MapSlotColumn::controller:
                if (value != SlotRuleValues::humanController && value != SlotRuleValues::computerController &&
                    value != SlotRuleValues::mapController && value != SlotRuleValues::anyController) {
                    return "a controller is human, computer, map or any";
                }
                return "";
            case MapSlotColumn::controllerLocked:
            case MapSlotColumn::factionHidden:
            case MapSlotColumn::difficultyLocked:
                if (value != "1" && value != "0") {
                    return "a flag is 1 or 0";
                }
                return "";
            case MapSlotColumn::difficulty:
                if (!value.empty() && value != SlotRuleValues::easyDifficulty &&
                    value != SlotRuleValues::mediumDifficulty && value != SlotRuleValues::hardDifficulty) {
                    return "a difficulty is easy, medium, hard or empty (the lobby's)";
                }
                return "";
            case MapSlotColumn::startingObjects:
                if (value != SlotRuleValues::factionStartingObjects && value != SlotRuleValues::noStartingObjects) {
                    return "starting_objects is faction or none";
                }
                return "";
            case MapSlotColumn::factions:
            case MapSlotColumn::startPositions:
            case MapSlotColumn::teams:
            case MapSlotColumn::startingMoney:
                return "";
        }
        return "";
    }

    commands::Error SlotRulesCommandParser::error(std::string_view code, std::string note) const {
        return commands::Error{std::string(code), std::move(note), std::nullopt, {}};
    }

    commands::Error SlotRulesCommandParser::missing(std::string_view name, std::string_view what) const {
        return this->error("error:missing_argument", std::string(name) + ": missing " + std::string(what));
    }

    commands::Error SlotRulesCommandParser::bad(std::string_view name, std::string_view what) const {
        return this->error("error:bad_argument", std::string(name) + ": " + std::string(what));
    }
}
