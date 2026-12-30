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

#include "end_triggers_engine_functions_mock.h"

#include "end_triggers/death_type_names.h"
#include "end_triggers/difficulty_names.h"
#include "end_triggers/function_table.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/radar_event_type_names.h"

#include <algorithm>

using namespace etg;

namespace end_triggers_tests {

    std::int32_t EngineFunctionsMock::link(const LinkRequest& linkRequest) {
        this->calls.push_back(LinkCall{linkRequest});
        const FunctionEntry& functionEntry = builtInFunctionTable().at(linkRequest.functionId);
        const LinkArgument& linkArgument = linkRequest.linkArguments.at(0);
        // The engine's enumerations: the enumerator of the name, as the game links it.
        const auto enumerator = [&](std::span<const std::string_view> names) {
            const std::string& name = std::get<std::string>(linkArgument.value);
            return static_cast<std::int32_t>(std::find(names.begin(), names.end(), name) - names.begin());
        };
        if (functionEntry.id == "kind_of") {
            return enumerator(kindOfNames);
        }
        if (functionEntry.id == "object_status") {
            return enumerator(objectStatusNames);
        }
        if (functionEntry.id == "death_type") {
            return enumerator(deathTypeNames);
        }
        if (functionEntry.id == "radar_event_type") {
            return enumerator(radarEventTypeNames) + 1;  // RADAR_EVENT_INVALID is 0
        }
        if (functionEntry.id == "difficulty") {
            return enumerator(difficultyNames);
        }
        if (functionEntry.id == "side") {
            const auto found = this->sides.find(std::get<std::string>(linkArgument.value));
            return found == this->sides.end() ? -1 : found->second;
        }
        if (functionEntry.id == "area") {
            const auto found = this->areas.find(std::get<std::string>(linkArgument.value));
            return found == this->areas.end() ? 0 : found->second;
        }
        if (functionEntry.id == "waypoint") {
            const auto found = this->waypoints.find(std::get<std::string>(linkArgument.value));
            return found == this->waypoints.end() ? noPositionValue : found->second;
        }
        if (const auto* name = std::get_if<std::string>(&linkArgument.value)) {
            if (*name == "TechOilDerrick") {
                return 7;
            }
            if (*name == "GLABlackMarket") {
                return 9;
            }
            if (name->empty()) {
                return 0;
            }
            return 8;
        }
        return 100 + std::get<std::int32_t>(linkArgument.value);
    }

    std::int32_t
    EngineFunctionsMock::call(const Program& program, FunctionId functionId, std::span<const std::int32_t> arguments) {
        this->calls.push_back(CallCall{functionId, std::vector<std::int32_t>(arguments.begin(), arguments.end())});
        const FunctionEntry& functionEntry = builtInFunctionTable().at(functionId);
        if (functionEntry.id == "message.all") {
            if (this->onMessage) {
                this->onMessage();
            }
        }
        if (functionEntry.id == "oil.set_income") {
            for (auto& [type, amount]: this->depositAmounts) {
                if (arguments[0] == 0 || arguments[0] == type) {
                    amount = arguments[1];
                }
            }
        }
        if (functionEntry.id == "object.is_kind_of") {
            return this->kindsOf.contains({arguments[0], arguments[1]}) ? 1 : 0;
        }
        if (functionEntry.id == "object.is_structure") {
            return this->structures.contains(arguments[0]) ? 1 : 0;
        }
        if (functionEntry.id == "object.test_status") {
            return this->statuses.contains({arguments[0], arguments[1]}) ? 1 : 0;
        }
        if (functionEntry.id == "area.contains") {
            if (this->objectAreas.empty()) {
                return this->areaContains;
            }
            const auto found = this->objectAreas.find(arguments[1]);
            return found != this->objectAreas.end() && found->second == arguments[0] ? 1 : 0;
        }
        if (functionEntry.id == "oil.show_income") {
            this->incomeDisplays[arguments[0]] = program.textConstants.at(static_cast<std::size_t>(arguments[1])).utf8;
        }
        if (functionEntry.id == "oil.hide_income") {
            this->incomeDisplays.erase(arguments[0]);
        }
        if (functionEntry.id == "object.controlling_player") {
            const auto found = this->controllingPlayers.find(arguments[0]);
            return found == this->controllingPlayers.end() ? -1 : found->second;
        }
        if (functionEntry.id == "player.is_playable_side") {
            return this->playableSides.contains(arguments[0]) ? 1 : 0;
        }
        if (functionEntry.id == "object_named") {
            const std::string& name = program.textConstants.at(static_cast<std::size_t>(arguments[0])).utf8;
            const auto found = this->objectsByName.find(name);
            return found == this->objectsByName.end() ? 0 : found->second;
        }
        if (functionEntry.id == "object.position") {
            const auto found = this->objectPositions.find(arguments[0]);
            return found == this->objectPositions.end() ? noPositionValue : found->second;
        }
        if (functionEntry.id == "object.facing_angle") {
            const auto found = this->facingAngles.find(arguments[0]);
            return found == this->facingAngles.end() ? 0 : found->second;
        }
        if (functionEntry.id == "object.current_waypoint") {
            const auto found = this->currentWaypoints.find(arguments[0]);
            return found == this->currentWaypoints.end() ? noPositionValue : found->second;
        }
        if (functionEntry.id == "object.create") {
            return this->createdObject;
        }
        if (functionEntry.id == "player.side") {
            const auto found = this->playerSides.find(arguments[0]);
            return found == this->playerSides.end() ? -1 : found->second;
        }
        if (functionEntry.id == "player.difficulty") {
            const auto found = this->playerDifficulties.find(arguments[0]);
            return found == this->playerDifficulties.end() ? -1 : found->second;
        }
        if (functionEntry.id == "player.are_allies") {
            return this->alliances.contains({arguments[0], arguments[1]}) ? 1 : 0;
        }
        if (functionEntry.id == "player.level") {
            const auto found = this->playerLevels.find(arguments[0]);
            return found == this->playerLevels.end() ? 0 : found->second;
        }
        if (functionEntry.id == "object.item_charges") {
            const std::string& itemName = program.textConstants.at(static_cast<std::size_t>(arguments[1])).utf8;
            const auto found = this->itemCharges.find({arguments[0], itemName});
            return found == this->itemCharges.end() ? 0 : found->second;
        }
        if (functionEntry.id == "player.money") {
            const auto found = this->playerMoneys.find(arguments[0]);
            return found == this->playerMoneys.end() ? 0 : found->second;
        }
        if (functionEntry.id == "start_player" || functionEntry.id == "player") {
            return 100 + arguments[0];
        }
        return 0;
    }

    std::optional<std::int32_t> EngineFunctionsMock::readPredefinedVariable(std::size_t predefinedVariableIndex,
                                                                            std::span<const std::int32_t> keys) {
        this->calls.push_back(
            ReadPredefinedVariableCall{predefinedVariableIndex, std::vector<std::int32_t>(keys.begin(), keys.end())});
        const auto found = this->depositAmounts.find(keys[0]);
        if (found == this->depositAmounts.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    bool EngineFunctionsMock::writePredefinedVariable(std::size_t predefinedVariableIndex,
                                                      std::span<const std::int32_t> keys,
                                                      std::int32_t value) {
        this->calls.push_back(WritePredefinedVariableCall{predefinedVariableIndex,
                                                          std::vector<std::int32_t>(keys.begin(), keys.end()),
                                                          value});
        const auto found = this->depositAmounts.find(keys[0]);
        if (found == this->depositAmounts.end()) {
            return false;
        }
        found->second = value;
        return true;
    }

    bool EngineFunctionsMock::hasObject(std::int32_t objectId) {
        this->calls.push_back(HasObjectCall{objectId});
        return this->goneObjects.count(objectId) == 0;
    }

    std::vector<EngineFunctionsMock::CallCall> EngineFunctionsMock::callsOf(std::string_view functionId) const {
        const FunctionId wantedFunctionId = builtInFunctionTable().findFunction(functionId).value();
        std::vector<CallCall> result;
        for (const Call& call: this->calls) {
            if (const auto* callCall = std::get_if<CallCall>(&call);
                callCall && callCall->functionId == wantedFunctionId) {
                result.push_back(*callCall);
            }
        }
        return result;
    }
}
