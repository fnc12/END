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

#include "end_triggers/engine_functions.h"
#include "end_triggers/position.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace end_triggers_tests {

    // EngineFunctions for the EndTriggers tests: records every call in `calls` with its arguments copied, and
    // answers with its public fields (object types and areas by name, a deposit amount per type, the KindOf and
    // ObjectStatus flags, the controlling players and playable sides, the areas objects stand in, the placed objects by
    // name, the waypoints by name and the objects' positions, the object object.create makes, the sides by name and the
    // players' sides, difficulties and alliances). The program a call
    // gets is the program under test, the same for every call, so it is not recorded.
    class EngineFunctionsMock final : public etg::EngineFunctions {
      public:
        struct LinkCall {
            etg::LinkRequest linkRequest;

            bool operator==(const LinkCall&) const = default;
        };

        struct CallCall {
            etg::FunctionId functionId = 0;
            std::vector<std::int32_t> arguments;

            bool operator==(const CallCall&) const = default;
        };

        struct ReadPredefinedVariableCall {
            std::size_t predefinedVariableIndex = 0;
            std::vector<std::int32_t> keys;

            bool operator==(const ReadPredefinedVariableCall&) const = default;
        };

        struct WritePredefinedVariableCall {
            std::size_t predefinedVariableIndex = 0;
            std::vector<std::int32_t> keys;
            std::int32_t value = 0;

            bool operator==(const WritePredefinedVariableCall&) const = default;
        };

        struct HasObjectCall {
            std::int32_t objectId = 0;

            bool operator==(const HasObjectCall&) const = default;
        };

        using Call =
            std::variant<LinkCall, CallCall, ReadPredefinedVariableCall, WritePredefinedVariableCall, HasObjectCall>;

        // The calls in the order they were made.
        std::vector<Call> calls;

        // Runs inside message.all when set (an action that raises an engine event, as a kill will).
        std::function<void()> onMessage;
        // The deposit amount of each object type (DepositAmount[...]); oil.set_income changes them.
        std::map<std::int32_t, std::int32_t> depositAmounts{{7, 200}, {9, 20}};
        // What area.contains answers for every object while objectAreas is empty.
        std::int32_t areaContains = 1;
        // The KindOf flags and the ObjectStatus flags each object has: (object ID, the engine's enumerator).
        std::set<std::pair<std::int32_t, std::int32_t>> kindsOf;
        std::set<std::pair<std::int32_t, std::int32_t>> statuses;
        // The controlling player of each object (object ID, player index; none: -1), and the players that are a
        // playable side.
        std::map<std::int32_t, std::int32_t> controllingPlayers;
        std::set<std::int32_t> playableSides;
        // The areas by name (area("..."): its link value), and the area each object stands in.
        std::map<std::string, std::int32_t> areas{{"Strait", 31},
                                                  {"Kharg", 32},
                                                  {"Center", 33},
                                                  {"Oil NW", 34},
                                                  {"Oil SE", 35},
                                                  {"Supplies SW", 36},
                                                  {"Supplies NE", 37}};
        std::map<std::int32_t, std::int32_t> objectAreas;
        // The placed objects of the map by name (object_named("..."): its object ID; none: no object, 0).
        std::map<std::string, std::int32_t> objectsByName;
        // The waypoints of the map by name (waypoint("..."): its position cell; none: no position), and the position
        // cell of each object (object.position; none: no position).
        std::map<std::string, std::int32_t> waypoints{{"Home", etg::Position{1000, 2000}.cell()}};
        std::map<std::int32_t, std::int32_t> objectPositions;
        // The facing angle of each object (object.facing_angle: a fixed cell of radians; none: 0.0) and the waypoint
        // each object walks to on its path (object.current_waypoint: its position cell; none: no position).
        std::map<std::int32_t, std::int32_t> facingAngles;
        std::map<std::int32_t, std::int32_t> currentWaypoints;
        // What object.create gives: the object ID of the object it made (0: it made none, no object).
        std::int32_t createdObject = 0;
        // The sides by name (side("..."): its side value; none: no side, -1) and the side of each player (player
        // index, side value; none: no side).
        std::map<std::string, std::int32_t> sides{{"America", 2}, {"China", 3}, {"GLA", 4}};
        std::map<std::int32_t, std::int32_t> playerSides;
        // The difficulty of each player (player index, the engine's enumerator; none: no difficulty, -1).
        std::map<std::int32_t, std::int32_t> playerDifficulties;
        // The pairs of players that are allies (player.are_allies, in this order).
        std::set<std::pair<std::int32_t, std::int32_t>> alliances;
        // The general's level of each player (player.level; none: 0, no player).
        std::map<std::int32_t, std::int32_t> playerLevels;
        // The objects that are structures (object.is_structure).
        std::set<std::int32_t> structures;
        // The money of each player (player.money; none: 0, no player).
        std::map<std::int32_t, std::int32_t> playerMoneys;
        // The charges of each object's items by the item's upgrade name (object.item_charges; none: 0).
        std::map<std::pair<std::int32_t, std::string>, std::int32_t> itemCharges;
        // The income displays on screen: (object type, text) by type; oil.show_income and oil.hide_income change
        // them.
        std::map<std::int32_t, std::string> incomeDisplays;
        // The objects that are gone (hasObject answers false for them; every other object is there).
        std::set<std::int32_t> goneObjects;

        std::int32_t link(const etg::LinkRequest& linkRequest) override;
        std::int32_t
        call(const etg::Program& program, etg::FunctionId functionId, std::span<const std::int32_t> arguments) override;
        std::optional<std::int32_t> readPredefinedVariable(std::size_t predefinedVariableIndex,
                                                           std::span<const std::int32_t> keys) override;
        bool writePredefinedVariable(std::size_t predefinedVariableIndex,
                                     std::span<const std::int32_t> keys,
                                     std::int32_t value) override;
        bool hasObject(std::int32_t objectId) override;

        // The calls of one function of the table (by its id), in order.
        std::vector<CallCall> callsOf(std::string_view functionId) const;
    };
}
