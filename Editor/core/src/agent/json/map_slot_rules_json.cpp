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

#include "agent/json/map_slot_rules_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const MapSlot& mapSlot) {
        json = Json::object();
        json["position"] = mapSlot.position;
        json["controller"] = mapSlot.controller;
        json["controller_locked"] = mapSlot.controllerLocked;
        json["factions"] = mapSlot.factions;
        json["faction_hidden"] = mapSlot.factionHidden;
        json["difficulty"] = mapSlot.difficulty;
        json["difficulty_locked"] = mapSlot.difficultyLocked;
        json["start_positions"] = mapSlot.startPositions;
        json["teams"] = mapSlot.teams;
        json["starting_objects"] = mapSlot.startingObjects;
        json["starting_money"] = mapSlot.startingMoney;
    }

    void from_json(const Json& json, MapSlot& mapSlot) {
        json.at("position").get_to(mapSlot.position);
        json.at("controller").get_to(mapSlot.controller);
        json.at("controller_locked").get_to(mapSlot.controllerLocked);
        json.at("factions").get_to(mapSlot.factions);
        json.at("faction_hidden").get_to(mapSlot.factionHidden);
        json.at("difficulty").get_to(mapSlot.difficulty);
        json.at("difficulty_locked").get_to(mapSlot.difficultyLocked);
        json.at("start_positions").get_to(mapSlot.startPositions);
        json.at("teams").get_to(mapSlot.teams);
        json.at("starting_objects").get_to(mapSlot.startingObjects);
        json.at("starting_money").get_to(mapSlot.startingMoney);
    }

    void to_json(Json& json, const MapRule& mapRule) {
        json = Json::object();
        json["key"] = mapRule.key;
        json["value"] = mapRule.value;
    }

    void from_json(const Json& json, MapRule& mapRule) {
        json.at("key").get_to(mapRule.key);
        json.at("value").get_to(mapRule.value);
    }

    void to_json(Json& json, const MapSlotRules& mapSlotRules) {
        json = Json::object();
        json["slots"] = mapSlotRules.slots;
        json["rules"] = mapSlotRules.rules;
        json["problem"] = mapSlotRules.problem;
    }

    void from_json(const Json& json, MapSlotRules& mapSlotRules) {
        json.at("slots").get_to(mapSlotRules.slots);
        json.at("rules").get_to(mapSlotRules.rules);
        json.at("problem").get_to(mapSlotRules.problem);
    }
}
