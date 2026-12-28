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

// The map's slot rules in the editor core (slot_rules/): the map.slots.* and map.rules.* commands read once
// (SlotRulesCommandParser), run on a map's rules (SlotRulesEditor), and the checks a map's rules must pass before it
// is saved (SlotStartPositionCheck, SlotRulesCheck).
#include "command_arguments.h"
#include "slot_rules/map_slot_column_names.h"
#include "slot_rules/slot_rules_check.h"
#include "slot_rules/slot_rules_command_parser.h"
#include "slot_rules/slot_rules_editor.h"
#include "slot_rules/slot_start_position_check.h"

#include "end_map/map_rule_names.h"
#include "end_map/slot_rule_values.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>

using namespace end_editor;

namespace {
    commands::CommandArguments arguments(std::vector<std::string> values) {
        return commands::CommandArguments(std::move(values));
    }

    end_map::MapSlotRow slotRow(std::int64_t position, std::string controller) {
        end_map::MapSlotRow mapSlotRow;
        mapSlotRow.position = position;
        mapSlotRow.controller = std::move(controller);
        mapSlotRow.startingObjects = std::string(end_map::SlotRuleValues::factionStartingObjects);
        return mapSlotRow;
    }

    // Two slots any player may take, as map.slots.add makes them.
    MapSlotRules twoOpenSlots() {
        MapSlotRules mapSlotRules;
        mapSlotRules.mapSlots.push_back(slotRow(0, "any"));
        mapSlotRules.mapSlots.push_back(slotRow(1, "any"));
        return mapSlotRules;
    }

    // A human without a start position in slot 0 and two computers the map's triggers drive, each at either of two
    // starts, victory by the triggers: rules the game plays on a map with two start positions.
    MapSlotRules humanAndTwoMapComputers() {
        MapSlotRules mapSlotRules;
        end_map::MapSlotRow human = slotRow(0, "human");
        human.startPositions = "none";
        mapSlotRules.mapSlots.push_back(std::move(human));
        for (std::int64_t position = 1; position <= 2; ++position) {
            end_map::MapSlotRow computer = slotRow(position, "map");
            computer.controllerLocked = true;
            computer.startPositions = "1;2";
            computer.teams = std::to_string(position);
            mapSlotRules.mapSlots.push_back(std::move(computer));
        }
        mapSlotRules.mapRules.push_back(end_map::MapRuleRow{"victory", "triggers"});
        return mapSlotRules;
    }
}

TEST_CASE("MapSlotColumnNames", "[name]") {
    const MapSlotColumnNames mapSlotColumnNames;
    const auto [mapSlotColumn, name] = GENERATE(std::make_pair(MapSlotColumn::controller, "controller"),
                                                std::make_pair(MapSlotColumn::controllerLocked, "controller_locked"),
                                                std::make_pair(MapSlotColumn::factions, "factions"),
                                                std::make_pair(MapSlotColumn::factionHidden, "faction_hidden"),
                                                std::make_pair(MapSlotColumn::difficulty, "difficulty"),
                                                std::make_pair(MapSlotColumn::difficultyLocked, "difficulty_locked"),
                                                std::make_pair(MapSlotColumn::startPositions, "start_positions"),
                                                std::make_pair(MapSlotColumn::teams, "teams"),
                                                std::make_pair(MapSlotColumn::startingObjects, "starting_objects"),
                                                std::make_pair(MapSlotColumn::startingMoney, "starting_money"));
    CHECK(mapSlotColumnNames.name(mapSlotColumn) == name);
    CHECK(mapSlotColumnNames.column(name) == mapSlotColumn);
}

TEST_CASE("MapSlotColumnNames", "[column]") {
    const MapSlotColumnNames mapSlotColumnNames;
    CHECK(mapSlotColumnNames.column("teams") == MapSlotColumn::teams);
    CHECK_FALSE(mapSlotColumnNames.column("colour"));
    CHECK_FALSE(mapSlotColumnNames.column(""));
}

TEST_CASE("SlotRulesCommandParser", "[handles]") {
    const SlotRulesCommandParser slotRulesCommandParser;
    CHECK(slotRulesCommandParser.handles("map.slots.add"));
    CHECK(slotRulesCommandParser.handles("map.slots.set"));
    CHECK(slotRulesCommandParser.handles("map.rules.set"));
    CHECK_FALSE(slotRulesCommandParser.handles("map.save"));
    CHECK_FALSE(slotRulesCommandParser.handles("map.world_info.set"));
    CHECK_FALSE(slotRulesCommandParser.handles("map.slotsx"));
}

TEST_CASE("SlotRulesCommandParser", "[parse]") {
    const SlotRulesCommandParser slotRulesCommandParser;
    const auto parsed = [&](std::string_view name, std::vector<std::string> values) {
        return slotRulesCommandParser.parse(name, arguments(std::move(values)));
    };
    const auto refusalCode = [&](std::string_view name, std::vector<std::string> values) {
        auto result = parsed(name, std::move(values));
        REQUIRE(std::holds_alternative<commands::Error>(result));
        return std::get<commands::Error>(result).code;
    };

    SECTION("map.slots.add") {
        CHECK(parsed("map.slots.add", {}) == std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{AddMapSlot{}}));
    }
    SECTION("map.slots.delete") {
        CHECK(parsed("map.slots.delete", {"2"}) ==
              std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{DeleteMapSlot{2}}));
        CHECK(refusalCode("map.slots.delete", {}) == "error:missing_argument");
        const auto position = GENERATE(as<std::string>{}, "-1", "8", "x", "1.5");
        CHECK(refusalCode("map.slots.delete", {position}) == "error:bad_argument");
    }
    SECTION("map.slots.set: every column by its store name") {
        const auto [column, mapSlotColumn, value] =
            GENERATE(std::make_tuple("controller", MapSlotColumn::controller, "map"),
                     std::make_tuple("controller_locked", MapSlotColumn::controllerLocked, "1"),
                     std::make_tuple("factions", MapSlotColumn::factions, "FactionAmerica;FactionChina"),
                     std::make_tuple("faction_hidden", MapSlotColumn::factionHidden, "0"),
                     std::make_tuple("difficulty", MapSlotColumn::difficulty, "hard"),
                     std::make_tuple("difficulty", MapSlotColumn::difficulty, ""),
                     std::make_tuple("difficulty_locked", MapSlotColumn::difficultyLocked, "1"),
                     std::make_tuple("start_positions", MapSlotColumn::startPositions, "none"),
                     std::make_tuple("teams", MapSlotColumn::teams, "1;2"),
                     std::make_tuple("starting_objects", MapSlotColumn::startingObjects, "none"),
                     std::make_tuple("starting_money", MapSlotColumn::startingMoney, "0"),
                     std::make_tuple("starting_money", MapSlotColumn::startingMoney, "10000"),
                     std::make_tuple("starting_money", MapSlotColumn::startingMoney, ""),
                     // Any text, as a list's: the slot rules' check says what is wrong with it.
                     std::make_tuple("starting_money", MapSlotColumn::startingMoney, "lots"));
        CHECK(parsed("map.slots.set", {"1", column, value}) ==
              std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{SetMapSlot{1, mapSlotColumn, value}}));
    }
    SECTION("map.slots.set: refused when it is not read") {
        CHECK(refusalCode("map.slots.set", {"1", "controller"}) == "error:missing_argument");
        CHECK(refusalCode("map.slots.set", {}) == "error:missing_argument");
        CHECK(refusalCode("map.slots.set", {"9", "controller", "map"}) == "error:bad_argument");
        CHECK(refusalCode("map.slots.set", {"1", "colour", "red"}) == "error:bad_argument");
        const auto [column, value] = GENERATE(std::make_pair("controller", "robot"),
                                              std::make_pair("controller", ""),
                                              std::make_pair("controller_locked", "yes"),
                                              std::make_pair("faction_hidden", ""),
                                              std::make_pair("difficulty", "brutal"),
                                              std::make_pair("difficulty_locked", "2"),
                                              std::make_pair("starting_objects", "all"));
        CHECK(refusalCode("map.slots.set", {"1", column, value}) == "error:bad_argument");
    }
    SECTION("map.slots.clear") {
        CHECK(parsed("map.slots.clear", {}) ==
              std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{ClearMapSlots{}}));
    }
    SECTION("map.rules.set: victory") {
        const auto value = GENERATE(as<std::string>{}, "engine", "triggers");
        CHECK(parsed("map.rules.set", {"victory", value}) ==
              std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{SetMapRule{"victory", value}}));
        CHECK(refusalCode("map.rules.set", {"victory"}) == "error:missing_argument");
        CHECK(refusalCode("map.rules.set", {"weather", "rain"}) == "error:bad_argument");
        CHECK(refusalCode("map.rules.set", {"victory", "points"}) == "error:bad_argument");
    }
    SECTION("map.rules.set: general_powers") {
        const auto value = GENERATE(as<std::string>{}, "on", "off");
        CHECK(parsed("map.rules.set", {"general_powers", value}) ==
              std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{SetMapRule{"general_powers", value}}));
        CHECK(refusalCode("map.rules.set", {"general_powers"}) == "error:missing_argument");
        const auto badValue = GENERATE(as<std::string>{}, "", "none", "engine", "1");
        CHECK(refusalCode("map.rules.set", {"general_powers", badValue}) == "error:bad_argument");
    }
    SECTION("map.rules.set: radar") {
        const auto value = GENERATE(as<std::string>{}, "normal", "on");
        CHECK(parsed("map.rules.set", {"radar", value}) ==
              std::variant<SlotRulesEdit, commands::Error>(SlotRulesEdit{SetMapRule{"radar", value}}));
        CHECK(refusalCode("map.rules.set", {"radar"}) == "error:missing_argument");
        const auto badValue = GENERATE(as<std::string>{}, "", "off", "always", "1");
        CHECK(refusalCode("map.rules.set", {"radar", badValue}) == "error:bad_argument");
    }
    SECTION("an unknown command of its names") {
        CHECK(refusalCode("map.slots.fly", {}) == "error:unknown_command");
    }
}

TEST_CASE("SlotRulesEditor", "[run]") {
    const SlotRulesEditor slotRulesEditor;

    SECTION("map.slots.add: a slot any player may take, after the others") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        const auto result = slotRulesEditor.run(AddMapSlot{}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Added slot 2");
        auto expected = twoOpenSlots();
        expected.mapSlots.push_back(slotRow(2, "any"));
        CHECK(mapSlotRules == expected);
    }
    SECTION("map.slots.add: refused when the lobby's slots are all there") {
        MapSlotRules mapSlotRules;
        for (std::int64_t position = 0; position < end_map::SlotRuleValues::maximumSlots; ++position) {
            mapSlotRules.mapSlots.push_back(slotRow(position, "any"));
        }
        const auto before = mapSlotRules;
        const auto result = slotRulesEditor.run(AddMapSlot{}, mapSlotRules);
        CHECK(result.error == "the lobby has 8 slots, the map has them all");
        CHECK(mapSlotRules == before);
    }
    SECTION("map.slots.delete: the slots after it move up") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        mapSlotRules.mapSlots.push_back(slotRow(2, "map"));
        const auto result = slotRulesEditor.run(DeleteMapSlot{1}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Deleted slot 1");
        MapSlotRules expected;
        expected.mapSlots.push_back(slotRow(0, "any"));
        expected.mapSlots.push_back(slotRow(1, "map"));
        CHECK(mapSlotRules == expected);
    }
    SECTION("map.slots.delete: refused for a slot the map does not have") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        const auto result = slotRulesEditor.run(DeleteMapSlot{2}, mapSlotRules);
        CHECK(result.error == "the map has no slot 2");
        CHECK(mapSlotRules == twoOpenSlots());
    }
    SECTION("map.slots.set: each column") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::controller, "map"}, mapSlotRules).done ==
              "Slot 1: controller = map");
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::controllerLocked, "1"}, mapSlotRules).done ==
              "Slot 1: controller_locked = 1");
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::factions, "FactionChina"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::factionHidden, "1"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::difficulty, "hard"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::difficultyLocked, "1"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::startPositions, "2"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::teams, "2"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::startingObjects, "none"}, mapSlotRules).error.empty());
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::startingMoney, "0"}, mapSlotRules).done ==
              "Slot 1: starting_money = 0");
        auto expected = twoOpenSlots();
        auto& slot = expected.mapSlots.at(1);
        slot.controller = "map";
        slot.controllerLocked = true;
        slot.factions = "FactionChina";
        slot.factionHidden = true;
        slot.difficulty = "hard";
        slot.difficultyLocked = true;
        slot.startPositions = "2";
        slot.teams = "2";
        slot.startingObjects = "none";
        slot.startingMoney = "0";
        CHECK(mapSlotRules == expected);
        // Back to the lobby's money.
        CHECK(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::startingMoney, ""}, mapSlotRules).error.empty());
        CHECK(mapSlotRules.mapSlots.at(1).startingMoney.empty());
        CHECK_FALSE(slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::startingMoney, ""}, mapSlotRules).error.empty());
    }
    SECTION("map.slots.set: a rule the checker refuses is kept, the next edit may make it right") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        const auto result = slotRulesEditor.run(SetMapSlot{1, MapSlotColumn::teams, "5;1"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(mapSlotRules.mapSlots.at(1).teams == "5;1");
    }
    SECTION("map.slots.set: refused for a slot the map does not have, or a value it has already") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        CHECK(slotRulesEditor.run(SetMapSlot{3, MapSlotColumn::controller, "map"}, mapSlotRules).error ==
              "the map has no slot 3");
        CHECK(slotRulesEditor.run(SetMapSlot{0, MapSlotColumn::controller, "any"}, mapSlotRules).error ==
              "slot 0: controller is any already");
        CHECK(mapSlotRules == twoOpenSlots());
    }
    SECTION("map.slots.clear: no slot rules and no map rules, the map plays as a map without them") {
        MapSlotRules mapSlotRules = humanAndTwoMapComputers();
        const auto result = slotRulesEditor.run(ClearMapSlots{}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Cleared the slot rules");
        CHECK(mapSlotRules == MapSlotRules{});
        CHECK(slotRulesEditor.run(ClearMapSlots{}, mapSlotRules).error == "the map has no slot rules");
    }
    SECTION("map.rules.set: victory by triggers is a row, by the engine no row (the default)") {
        MapSlotRules mapSlotRules = twoOpenSlots();
        auto result = slotRulesEditor.run(SetMapRule{"victory", "triggers"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Map rule: victory = triggers");
        CHECK(mapSlotRules.mapRules == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
        CHECK(slotRulesEditor.run(SetMapRule{"victory", "triggers"}, mapSlotRules).error ==
              "victory is triggers already");
        result = slotRulesEditor.run(SetMapRule{"victory", "engine"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Map rule: victory = engine");
        CHECK(mapSlotRules.mapRules.empty());
        CHECK(slotRulesEditor.run(SetMapRule{"victory", "engine"}, mapSlotRules).error == "victory is engine already");
    }
    SECTION("map.rules.set: general's powers off is a row, on no row (the default), in name order with victory") {
        MapSlotRules mapSlotRules = humanAndTwoMapComputers();
        CHECK(slotRulesEditor.run(SetMapRule{"general_powers", "on"}, mapSlotRules).error ==
              "general_powers is on already");
        auto result = slotRulesEditor.run(SetMapRule{"general_powers", "off"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Map rule: general_powers = off");
        CHECK(mapSlotRules.mapRules ==
              std::vector<end_map::MapRuleRow>{{"general_powers", "off"}, {"victory", "triggers"}});
        CHECK(slotRulesEditor.run(SetMapRule{"general_powers", "off"}, mapSlotRules).error ==
              "general_powers is off already");
        result = slotRulesEditor.run(SetMapRule{"general_powers", "on"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Map rule: general_powers = on");
        CHECK(mapSlotRules.mapRules == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
    }
    SECTION("map.rules.set: the radar on is a row, normal no row (the default), in name order with the others") {
        MapSlotRules mapSlotRules = humanAndTwoMapComputers();
        CHECK(slotRulesEditor.run(SetMapRule{"radar", "normal"}, mapSlotRules).error == "radar is normal already");
        CHECK(slotRulesEditor.run(SetMapRule{"general_powers", "off"}, mapSlotRules).error.empty());
        auto result = slotRulesEditor.run(SetMapRule{"radar", "on"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Map rule: radar = on");
        CHECK(mapSlotRules.mapRules == std::vector<end_map::MapRuleRow>{{"general_powers", "off"},
                                                                         {"radar", "on"},
                                                                         {"victory", "triggers"}});
        CHECK(slotRulesEditor.run(SetMapRule{"radar", "on"}, mapSlotRules).error == "radar is on already");
        result = slotRulesEditor.run(SetMapRule{"radar", "normal"}, mapSlotRules);
        CHECK(result.error.empty());
        CHECK(result.done == "Map rule: radar = normal");
        CHECK(mapSlotRules.mapRules ==
              std::vector<end_map::MapRuleRow>{{"general_powers", "off"}, {"victory", "triggers"}});
    }
}

TEST_CASE("SlotStartPositionCheck", "[check]") {
    const SlotStartPositionCheck slotStartPositionCheck;

    SECTION("no slot rules: nothing to check") {
        CHECK_FALSE(slotStartPositionCheck.check(MapSlotRules{}, 0));
    }
    SECTION("a human without a start position and two computers on a map with two") {
        CHECK_FALSE(slotStartPositionCheck.check(humanAndTwoMapComputers(), 2));
    }
    SECTION("more slots take a start position than the map has") {
        auto mapSlotRules = twoOpenSlots();
        mapSlotRules.mapSlots.push_back(slotRow(2, "any"));
        CHECK(slotStartPositionCheck.check(mapSlotRules, 2) ==
              "map_slots: 3 slots take a start position, the map has 2");
        mapSlotRules.mapSlots.at(2).startPositions = "none";
        CHECK_FALSE(slotStartPositionCheck.check(mapSlotRules, 2));
    }
    SECTION("a slot may take a start position the map does not have") {
        auto mapSlotRules = twoOpenSlots();
        mapSlotRules.mapSlots.at(1).startPositions = "1;3";
        CHECK(slotStartPositionCheck.check(mapSlotRules, 2) ==
              "map_slots: slot 1 may take start position 3, the map has 2");
        CHECK_FALSE(slotStartPositionCheck.check(mapSlotRules, 3));
    }
}

TEST_CASE("SlotRulesCheck", "[problem]") {
    const SlotRulesCheck slotRulesCheck;

    SECTION("no slot rules") {
        CHECK(slotRulesCheck.problem(MapSlotRules{}, 0).empty());
    }
    SECTION("what the END map's checker refuses, in its words") {
        auto mapSlotRules = twoOpenSlots();
        mapSlotRules.mapSlots.at(0).controller = "map";
        CHECK(slotRulesCheck.problem(mapSlotRules, 2) ==
              "map_slots: slot 0 is the host's, so a human must be able to take it");
        auto badStartingMoney = twoOpenSlots();
        badStartingMoney.mapSlots.at(1).startingMoney = "lots";
        CHECK(slotRulesCheck.problem(badStartingMoney, 2) ==
              "map_slots: slot 1: starting_money: 'lots' is not a number from 0 to 2147483647");
        auto startingMoneyAndNoGeneralPowers = twoOpenSlots();
        startingMoneyAndNoGeneralPowers.mapSlots.at(1).startingMoney = "0";
        startingMoneyAndNoGeneralPowers.mapRules.push_back(end_map::MapRuleRow{"general_powers", "off"});
        CHECK(slotRulesCheck.problem(startingMoneyAndNoGeneralPowers, 2).empty());
    }
    SECTION("rules the map cannot give: more start positions than it has") {
        CHECK(slotRulesCheck.problem(humanAndTwoMapComputers(), 1) ==
              "map_slots: 2 slots take a start position, the map has 1");
    }
}
