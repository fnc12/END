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

// The engine's implementations of the END trigger functions (see EndTriggerFunctions.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#define DEFINE_DEATH_NAMES

#include "GameLogic/EndTriggerFunctions.h"

#include "Common/GlobalData.h"
#include "Common/KindOf.h"
#include "Common/NameKeyGenerator.h"
#include "Common/ObjectStatusTypes.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/StructureCompletionScore.h"
#include "Common/Radar.h"
#include "Common/Team.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "Common/MapObject.h"
#include "Common/WellKnownKeys.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/Damage.h"
#include "GameLogic/EndTriggerClientEffects.h"
#include "GameLogic/EndTriggerOrders.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/LiveDepositTable.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/CreateModule.h"
#include "GameLogic/Module/InventoryBehavior.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/ReplayTrace.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/Scripts.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/VictoryConditions.h"
#include "GameNetwork/GameInfo.h"

#include "end_map/utf8_text.h"
#include "end_triggers/death_type_names.h"
#include "end_triggers/difficulty_names.h"
#include "end_triggers/fixed_point.h"
#include "end_triggers/function_table.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/position.h"
#include "end_triggers/radar_event_type_names.h"

#include <algorithm>
#include <array>
#include <format>
#include <iostream>
#include <limits>
#include <utility>

// The trigger library's lists of the engine's names have the engine's sizes (their names are
// compared at a map load: EndTriggerFunctions::checkEngineNames).
static_assert(etg::kindOfNames.size() == KINDOF_COUNT, "the trigger library's KindOf names are not the engine's");
static_assert(etg::objectStatusNames.size() == OBJECT_STATUS_COUNT,
              "the trigger library's ObjectStatus names are not the engine's");
static_assert(etg::deathTypeNames.size() == DEATH_NUM_TYPES,
              "the trigger library's DeathType names are not the engine's");
// The engine has no list of RadarEventType names: the library's names every enumerator but
// RADAR_EVENT_INVALID, in order (the name at index i is the enumerator i + 1).
static_assert(etg::radarEventTypeNames.size() == RADAR_EVENT_NUM_EVENTS - 1,
              "the trigger library's RadarEventType names are not the engine's");
// Nor of GameDifficulty names: the library's names every enumerator but DIFFICULTY_COUNT, in order.
static_assert(etg::difficultyNames.size() == DIFFICULTY_COUNT,
              "the trigger library's difficulty names are not the engine's");

namespace {
    // The index of a name in an engine name list (nullptr-terminated), -1 when it is not there.
    std::int32_t indexInNames(const char* const* names, std::string_view name) {
        for (std::int32_t index = 0; names[index] != nullptr; ++index) {
            if (name == names[index]) {
                return index;
            }
        }
        return -1;
    }

    // Whether an engine name list (nullptr-terminated) holds the library's names in the same order.
    bool sameNames(const char* const* names, std::span<const std::string_view> libraryNames) {
        std::size_t index = 0;
        for (; names[index] != nullptr; ++index) {
            if (index >= libraryNames.size() || libraryNames[index] != names[index]) {
                return false;
            }
        }
        return index == libraryNames.size();
    }
}

EndTriggerFunctions::EndTriggerFunctions(EndTriggerOrders& endTriggerOrders,
                                         EndTriggerClientEffects& endTriggerClientEffects) :
    endTriggerOrders(endTriggerOrders), endTriggerClientEffects(endTriggerClientEffects) {
    const etg::FunctionTable& functionTable = etg::builtInFunctionTable();
    const std::span<const etg::FunctionEntry> functionEntries = functionTable.functions();
    this->implementations.assign(functionEntries.size(), nullptr);
    this->linkImplementations.assign(functionEntries.size(), nullptr);
    const std::array<std::pair<std::string_view, Implementation>, 43> namedImplementations{{
        {"area.contains", &EndTriggerFunctions::areaContains},
        {"object.is_structure", &EndTriggerFunctions::objectIsStructure},
        {"object.is_kind_of", &EndTriggerFunctions::objectIsKindOf},
        {"object.test_status", &EndTriggerFunctions::objectTestStatus},
        {"start_player", &EndTriggerFunctions::startPlayer},
        {"player", &EndTriggerFunctions::player},
        {"oil.set_income", &EndTriggerFunctions::setOilIncome},
        {"oil.show_income", &EndTriggerFunctions::showOilIncome},
        {"oil.hide_income", &EndTriggerFunctions::hideOilIncome},
        {"message.all", &EndTriggerFunctions::messageToAll},
        {"radar.create_event", &EndTriggerFunctions::createRadarEvent},
        {"object.controlling_player", &EndTriggerFunctions::objectControllingPlayer},
        {"player.is_playable_side", &EndTriggerFunctions::playerIsPlayableSide},
        {"object_named", &EndTriggerFunctions::objectNamed},
        {"object.position", &EndTriggerFunctions::objectPosition},
        {"object.create", &EndTriggerFunctions::createObject},
        {"player.defeat", &EndTriggerFunctions::defeatPlayer},
        {"object.attack", &EndTriggerFunctions::orderAttack},
        {"object.stop", &EndTriggerFunctions::orderStop},
        {"object.move_to", &EndTriggerFunctions::orderMoveTo},
        {"player.side", &EndTriggerFunctions::playerSide},
        {"player.difficulty", &EndTriggerFunctions::playerDifficulty},
        {"player.are_allies", &EndTriggerFunctions::playersAreAllies},
        {"object.attack_move_to", &EndTriggerFunctions::orderAttackMoveTo},
        {"object.attack_move_path", &EndTriggerFunctions::orderAttackMovePath},
        {"object.facing_angle", &EndTriggerFunctions::objectFacingAngle},
        {"object.current_waypoint", &EndTriggerFunctions::objectCurrentWaypoint},
        {"sound.play", &EndTriggerFunctions::playSound},
        {"sound.play_for", &EndTriggerFunctions::playSoundForPlayer},
        {"sound.play_at", &EndTriggerFunctions::playSoundAt},
        {"music.play", &EndTriggerFunctions::playMusic},
        {"music.restore", &EndTriggerFunctions::restoreMusic},
        {"camera.move_to", &EndTriggerFunctions::moveCamera},
        {"player.level", &EndTriggerFunctions::playerLevel},
        {"object.set_max_health", &EndTriggerFunctions::setObjectMaxHealth},
        {"object.set_damage_bonus", &EndTriggerFunctions::setObjectDamageBonus},
        {"player.add_money", &EndTriggerFunctions::addPlayerMoney},
        {"player.money", &EndTriggerFunctions::playerMoney},
        {"player.set_cash_bounty", &EndTriggerFunctions::setPlayerCashBounty},
        {"object.item_charges", &EndTriggerFunctions::objectItemCharges},
        {"player.take_inventory", &EndTriggerFunctions::takePlayerInventory},
        {"player.give_inventory", &EndTriggerFunctions::givePlayerInventory},
        {"object.select", &EndTriggerFunctions::selectObject},
    }};
    const std::array<std::pair<std::string_view, LinkImplementation>, 11> namedLinkImplementations{{
        {"area", &EndTriggerFunctions::linkArea},
        {"object_type", &EndTriggerFunctions::linkObjectType},
        {"start_player", &EndTriggerFunctions::linkStartPlayer},
        {"player", &EndTriggerFunctions::linkPlayer},
        {"kind_of", &EndTriggerFunctions::linkKindOf},
        {"object_status", &EndTriggerFunctions::linkObjectStatus},
        {"death_type", &EndTriggerFunctions::linkDeathType},
        {"radar_event_type", &EndTriggerFunctions::linkRadarEventType},
        {"waypoint", &EndTriggerFunctions::linkWaypoint},
        {"side", &EndTriggerFunctions::linkSide},
        {"difficulty", &EndTriggerFunctions::linkDifficulty},
    }};
    // The events the engine raises where it makes the change (EndTriggers): they are not called.
    const std::array<std::string_view, 7> raisedEvents{"object.did_die",
                                                       "object.will_destroy",
                                                       "object.did_destroy",
                                                       "object.did_take_damage",
                                                       "object.did_finish_fight",
                                                       "object.did_buy_item",
                                                       "player.did_gain_level"};
    for (std::size_t index = 0; index < functionEntries.size(); ++index) {
        const etg::FunctionEntry& functionEntry = functionEntries[index];
        if (functionEntry.builtin != etg::Builtin::none) {
            continue;
        }
        bool found = false;
        for (const auto& [id, implementation]: namedImplementations) {
            if (id == functionEntry.id) {
                this->implementations.at(index) = implementation;
                found = true;
            }
        }
        for (const auto& [id, linkImplementation]: namedLinkImplementations) {
            if (id == functionEntry.id) {
                this->linkImplementations.at(index) = linkImplementation;
                found = true;
            }
        }
        if (functionEntry.functionKind == etg::FunctionKind::event &&
            std::find(raisedEvents.begin(), raisedEvents.end(), functionEntry.id) != raisedEvents.end()) {
            found = true;
        }
        if (!found) {
            if (!this->missingIds.empty()) {
                this->missingIds += ',';
            }
            this->missingIds += functionEntry.id;
        }
    }
    const std::span<const etg::PredefinedVariableEntry> predefinedVariables = functionTable.predefinedVariables();
    for (std::size_t index = 0; index < predefinedVariables.size(); ++index) {
        if (predefinedVariables[index].name == "DepositAmount") {
            this->depositAmountIndex = index;
        }
    }
    if (!this->depositAmountIndex) {
        if (!this->missingIds.empty()) {
            this->missingIds += ',';
        }
        this->missingIds += "DepositAmount";
    }
    DEBUG_ASSERTCRASH(this->missingIds.empty(),
                      ("EndTriggerFunctions - no implementation of %s", this->missingIds.c_str()));
}

void EndTriggerFunctions::clear() {
    this->linkedAreas.clear();
    this->linkedObjectTypes.clear();
}

const std::string& EndTriggerFunctions::missingImplementations() const {
    return this->missingIds;
}

std::int32_t EndTriggerFunctions::link(const etg::LinkRequest& linkRequest) {
    const LinkImplementation linkImplementation = this->linkImplementations.at(linkRequest.functionId);
    if (linkImplementation == nullptr) {
        DEBUG_CRASH(("EndTriggerFunctions::link - function %d cannot be linked", int(linkRequest.functionId)));
        return 0;
    }
    return (this->*linkImplementation)(linkRequest);
}

std::int32_t EndTriggerFunctions::call(const etg::Program& program,
                                       etg::FunctionId functionId,
                                       std::span<const std::int32_t> arguments) {
    const Implementation implementation = this->implementations.at(functionId);
    if (implementation == nullptr) {
        DEBUG_CRASH(("EndTriggerFunctions::call - function %d has no implementation", int(functionId)));
        return 0;
    }
    return (this->*implementation)(program, arguments);
}

std::optional<std::int32_t> EndTriggerFunctions::readPredefinedVariable(std::size_t predefinedVariableIndex,
                                                                        std::span<const std::int32_t> keys) {
    if (predefinedVariableIndex != this->depositAmountIndex || keys.size() != 1) {
        return std::nullopt;
    }
    const ThingTemplate* thingTemplate = this->objectTypeOf(keys[0]);
    if (thingTemplate == nullptr) {
        return std::nullopt;
    }
    return TheLiveDepositTable->amountOf(*thingTemplate);
}

bool EndTriggerFunctions::writePredefinedVariable(std::size_t predefinedVariableIndex,
                                                  std::span<const std::int32_t> keys,
                                                  std::int32_t value) {
    if (predefinedVariableIndex != this->depositAmountIndex || keys.size() != 1) {
        return false;
    }
    const ThingTemplate* thingTemplate = this->objectTypeOf(keys[0]);
    if (thingTemplate == nullptr) {
        return false;
    }
    return TheLiveDepositTable->setAmountOf(*thingTemplate, value);
}

bool EndTriggerFunctions::hasObject(std::int32_t objectId) {
    return this->objectOf(objectId) != nullptr;
}

const PolygonTrigger* EndTriggerFunctions::findArea(std::string_view name) const {
    for (const PolygonTrigger* polygonTrigger = PolygonTrigger::getFirstPolygonTrigger(); polygonTrigger != nullptr;
         polygonTrigger = polygonTrigger->getNext()) {
        if (std::string_view(polygonTrigger->getTriggerName().str()) == name) {
            return polygonTrigger;
        }
    }
    return nullptr;
}

const ThingTemplate* EndTriggerFunctions::findObjectType(std::string_view name) const {
    if (TheThingFactory == nullptr) {
        return nullptr;
    }
    for (const ThingTemplate* thingTemplate = TheThingFactory->firstTemplate(); thingTemplate != nullptr;
         thingTemplate = thingTemplate->friend_getNextTemplate()) {
        if (std::string_view(thingTemplate->getName().str()) == name) {
            return thingTemplate;
        }
    }
    return nullptr;
}

bool EndTriggerFunctions::hasPlacedObjectNamed(std::string_view name) const {
    for (MapObject* mapObject = MapObject::getFirstMapObject(); mapObject != nullptr;
         mapObject = mapObject->getNext()) {
        bool exists = false;
        const AsciiString objectName = mapObject->getProperties()->getAsciiString(TheKey_objectName, &exists);
        if (exists && std::string_view(objectName.str()) == name) {
            return true;
        }
    }
    return false;
}

const Waypoint* EndTriggerFunctions::findWaypoint(std::string_view name) const {
    if (TheTerrainLogic == nullptr) {
        return nullptr;
    }
    for (const Waypoint* waypoint = TheTerrainLogic->getFirstWaypoint(); waypoint != nullptr;
         waypoint = waypoint->getNext()) {
        if (std::string_view(waypoint->getName().str()) == name) {
            return waypoint;
        }
    }
    return nullptr;
}

std::string EndTriggerFunctions::checkEngineNames() const {
    std::string different;
    const auto check =
        [&different](const char* const* names, std::span<const std::string_view> libraryNames, std::string_view what) {
            if (sameNames(names, libraryNames)) {
                return;
            }
            if (!different.empty()) {
                different += ',';
            }
            different += what;
        };
    check(KindOfMaskType::s_bitNameList, etg::kindOfNames, "KindOf");
    check(ObjectStatusMaskType::s_bitNameList, etg::objectStatusNames, "ObjectStatus");
    check(TheDeathNames, etg::deathTypeNames, "DeathType");
    return different;
}

std::int32_t EndTriggerFunctions::linkArea(const etg::LinkRequest& linkRequest) {
    const PolygonTrigger* polygonTrigger = this->findArea(std::get<std::string>(linkRequest.linkArguments.at(0).value));
    if (polygonTrigger == nullptr) {
        return 0;
    }
    this->linkedAreas.push_back(*polygonTrigger);
    return static_cast<std::int32_t>(this->linkedAreas.size());
}

std::int32_t EndTriggerFunctions::linkObjectType(const etg::LinkRequest& linkRequest) {
    const std::string& name = std::get<std::string>(linkRequest.linkArguments.at(0).value);
    if (name.empty()) {
        return 0;
    }
    const ThingTemplate* thingTemplate = this->findObjectType(name);
    if (thingTemplate == nullptr) {
        return -1;
    }
    this->linkedObjectTypes.push_back(*thingTemplate);
    return static_cast<std::int32_t>(this->linkedObjectTypes.size());
}

std::int32_t EndTriggerFunctions::linkStartPlayer(const etg::LinkRequest& linkRequest) {
    const std::int32_t number = std::get<std::int32_t>(linkRequest.linkArguments.at(0).value);
    const std::array<std::int32_t, 1> arguments{number};
    return this->startPlayer(etg::Program{}, arguments);
}

std::int32_t EndTriggerFunctions::linkPlayer(const etg::LinkRequest& linkRequest) {
    return this->playerOfSlot(std::get<std::int32_t>(linkRequest.linkArguments.at(0).value) - 1);
}

std::int32_t EndTriggerFunctions::linkKindOf(const etg::LinkRequest& linkRequest) {
    return indexInNames(KindOfMaskType::s_bitNameList, std::get<std::string>(linkRequest.linkArguments.at(0).value));
}

std::int32_t EndTriggerFunctions::linkObjectStatus(const etg::LinkRequest& linkRequest) {
    return indexInNames(ObjectStatusMaskType::s_bitNameList,
                        std::get<std::string>(linkRequest.linkArguments.at(0).value));
}

std::int32_t EndTriggerFunctions::linkDeathType(const etg::LinkRequest& linkRequest) {
    return indexInNames(TheDeathNames, std::get<std::string>(linkRequest.linkArguments.at(0).value));
}

std::int32_t EndTriggerFunctions::linkRadarEventType(const etg::LinkRequest& linkRequest) {
    const std::string& name = std::get<std::string>(linkRequest.linkArguments.at(0).value);
    const auto found = std::find(etg::radarEventTypeNames.begin(), etg::radarEventTypeNames.end(), name);
    if (found == etg::radarEventTypeNames.end()) {
        return -1;
    }
    return static_cast<std::int32_t>(found - etg::radarEventTypeNames.begin()) + RADAR_EVENT_CONSTRUCTION;
}

std::int32_t EndTriggerFunctions::linkWaypoint(const etg::LinkRequest& linkRequest) {
    const Waypoint* waypoint = this->findWaypoint(std::get<std::string>(linkRequest.linkArguments.at(0).value));
    if (waypoint == nullptr) {
        return etg::noPositionValue;
    }
    return this->waypointPosition(*waypoint);
}

std::int32_t EndTriggerFunctions::waypointPosition(const Waypoint& waypoint) const {
    // Whole world units, truncated toward zero (END-TRIGGERS-DESIGN.md 9.2).
    const Coord3D* location = waypoint.getLocation();
    return etg::Position::clamped(static_cast<std::int64_t>(location->x), static_cast<std::int64_t>(location->y))
        .cell();
}

std::int32_t EndTriggerFunctions::linkSide(const etg::LinkRequest& linkRequest) {
    return this->sideOf(std::get<std::string>(linkRequest.linkArguments.at(0).value));
}

std::int32_t EndTriggerFunctions::linkDifficulty(const etg::LinkRequest& linkRequest) {
    const std::string& name = std::get<std::string>(linkRequest.linkArguments.at(0).value);
    const auto found = std::find(etg::difficultyNames.begin(), etg::difficultyNames.end(), name);
    if (found == etg::difficultyNames.end()) {
        return -1;
    }
    return static_cast<std::int32_t>(found - etg::difficultyNames.begin()) + DIFFICULTY_EASY;
}

const Object* EndTriggerFunctions::objectOf(std::int32_t objectID) const {
    return TheGameLogic->findObjectByID(static_cast<ObjectID>(objectID));
}

std::int32_t EndTriggerFunctions::objectIsKindOf(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Object* object = this->objectOf(arguments[0]);
    const std::int32_t kindOf = arguments[1];
    if (object == nullptr || kindOf < 0 || kindOf >= KINDOF_COUNT) {
        return 0;
    }
    return object->isKindOf(static_cast<KindOfType>(kindOf)) ? 1 : 0;
}

std::int32_t EndTriggerFunctions::objectTestStatus(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Object* object = this->objectOf(arguments[0]);
    const std::int32_t objectStatus = arguments[1];
    if (object == nullptr || objectStatus < 0 || objectStatus >= OBJECT_STATUS_COUNT) {
        return 0;
    }
    return object->testStatus(static_cast<ObjectStatusTypes>(objectStatus)) ? 1 : 0;
}

std::int32_t EndTriggerFunctions::areaContains(const etg::Program&, std::span<const std::int32_t> arguments) {
    const std::int32_t area = arguments[0];
    if (area < 1 || static_cast<std::size_t>(area) > this->linkedAreas.size()) {
        return 0;
    }
    const Object* object = this->objectOf(arguments[1]);
    if (object == nullptr) {
        return 0;
    }
    // Integer coordinates, truncated toward zero (END-TRIGGERS-DESIGN.md 9.2).
    const Coord3D* position = object->getPosition();
    ICoord3D point;
    point.x = static_cast<Int>(position->x);
    point.y = static_cast<Int>(position->y);
    point.z = static_cast<Int>(position->z);
    if (this->linkedAreas.at(static_cast<std::size_t>(area - 1)).get().pointInTrigger(point)) {
        return 1;
    }
    return 0;
}

std::int32_t EndTriggerFunctions::objectIsStructure(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Object* object = this->objectOf(arguments[0]);
    if (object != nullptr && object->isKindOf(KINDOF_STRUCTURE)) {
        return 1;
    }
    return 0;
}

std::int32_t EndTriggerFunctions::startPlayer(const etg::Program&, std::span<const std::int32_t> arguments) {
    // The occupied slot that starts at the position (0-based in the slot), as the map load places
    // the players (GameLogic.cpp, startPositionTeam).
    if (TheGameInfo == nullptr) {
        return -1;
    }
    const std::int32_t startPosition = arguments[0] - 1;
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const GameSlot* gameSlot = TheGameInfo->getConstSlot(slotIndex);
        if (gameSlot != nullptr && gameSlot->isOccupied() && gameSlot->getStartPos() == startPosition) {
            return this->playerOfSlot(slotIndex);
        }
    }
    return -1;
}

std::int32_t EndTriggerFunctions::player(const etg::Program&, std::span<const std::int32_t> arguments) {
    return this->playerOfSlot(arguments[0] - 1);
}

std::int32_t EndTriggerFunctions::objectControllingPlayer(const etg::Program&,
                                                          std::span<const std::int32_t> arguments) {
    // Object::getControllingPlayer: the player of the object's team now (a captured building's captor, a
    // garrisoned civilian building's garrison), as the engine asks it everywhere.
    const Object* object = this->objectOf(arguments[0]);
    if (object == nullptr) {
        return -1;
    }
    const Player* controllingPlayer = object->getControllingPlayer();
    if (controllingPlayer == nullptr) {
        return -1;
    }
    return controllingPlayer->getPlayerIndex();
}

std::int32_t EndTriggerFunctions::playerIsPlayableSide(const etg::Program&, std::span<const std::int32_t> arguments) {
    // Player::isPlayableSide, what Object::scoreTheKill asks of the dead object's player.
    const std::int32_t playerIndex = arguments[0];
    if (ThePlayerList == nullptr || playerIndex < 0 || playerIndex >= ThePlayerList->getPlayerCount()) {
        return 0;
    }
    const Player* candidate = ThePlayerList->getNthPlayer(playerIndex);
    if (candidate == nullptr) {
        return 0;
    }
    return candidate->isPlayableSide() ? 1 : 0;
}

std::int32_t EndTriggerFunctions::playerOfSlot(std::int32_t slot) const {
    if (ThePlayerList == nullptr || TheNameKeyGenerator == nullptr) {
        return -1;
    }
    AsciiString playerName;
    playerName.format("player%d", int(slot));  // the slot's player (startNewGame)
    for (Int index = 0; index < ThePlayerList->getPlayerCount(); ++index) {
        const Player* candidate = ThePlayerList->getNthPlayer(index);
        if (candidate != nullptr && TheNameKeyGenerator->keyToName(candidate->getPlayerNameKey()) == playerName) {
            return candidate->getPlayerIndex();
        }
    }
    return -1;
}

const ThingTemplate* EndTriggerFunctions::objectTypeOf(std::int32_t objectType) const {
    if (objectType < 1 || static_cast<std::size_t>(objectType) > this->linkedObjectTypes.size()) {
        return nullptr;
    }
    return &this->linkedObjectTypes.at(static_cast<std::size_t>(objectType - 1)).get();
}

std::string EndTriggerFunctions::objectTypeName(std::int32_t objectType) const {
    const ThingTemplate* thingTemplate = this->objectTypeOf(objectType);
    if (thingTemplate == nullptr) {
        return std::string();
    }
    return thingTemplate->getName().str();
}

std::int32_t EndTriggerFunctions::setOilIncome(const etg::Program&, std::span<const std::int32_t> arguments) {
    // object_type("") (0) is every type; a type the table does not have changes nothing, as the legacy
    // OIL_DERRICK_SET_INCOME.
    const std::int32_t objectType = arguments[0];
    if (objectType == 0) {
        TheLiveDepositTable->setEveryAmount(arguments[1]);
        return 0;
    }
    if (const ThingTemplate* thingTemplate = this->objectTypeOf(objectType)) {
        TheLiveDepositTable->setAmountOf(*thingTemplate, arguments[1]);
    }
    return 0;
}

std::int32_t EndTriggerFunctions::showOilIncome(const etg::Program& program, std::span<const std::int32_t> arguments) {
    if (TheInGameUI != nullptr) {
        TheInGameUI->addIncomeDisplay(AsciiString(this->objectTypeName(arguments[0]).c_str()),
                                      this->text(program, arguments[1]));
    }
    return 0;
}

std::int32_t EndTriggerFunctions::hideOilIncome(const etg::Program&, std::span<const std::int32_t> arguments) {
    if (TheInGameUI != nullptr) {
        TheInGameUI->removeIncomeDisplay(AsciiString(this->objectTypeName(arguments[0]).c_str()));
    }
    return 0;
}

std::int32_t EndTriggerFunctions::messageToAll(const etg::Program& program, std::span<const std::int32_t> arguments) {
    const UnicodeString message = this->text(program, arguments[0]);
    if (TheGlobalData != nullptr && TheGlobalData->m_headless) {
        AsciiString line;
        line.translate(message);
        std::cerr << std::format("TEST_MAP trigger_message frame={} text='{}'\n", TheGameLogic->getFrame(), line.str());
    }
    // -replayTrace: a "message" line.
    if (TheReplayTrace->isOn()) {
        AsciiString line;
        line.translate(message);
        TheReplayTrace->triggerMessage(line.str());
    }
    if (TheInGameUI != nullptr) {
        TheInGameUI->messageNoFormat(message);
    }
    return 0;
}

std::int32_t EndTriggerFunctions::createRadarEvent(const etg::Program&, std::span<const std::int32_t> arguments) {
    // What EA's OBJECT_CREATE_RADAR_EVENT does (ScriptActions::doObjectRadarCreateEvent): the event at the
    // object's position, for every player. The radar's events are client display: Radar::crc adds
    // nothing to the logic CRC and no logic reads them; every client raises the same event in the same
    // frame, as it runs the same triggers. A DESTROYED object (object.did_destroy) still has its position.
    const Object* object = this->objectOf(arguments[0]);
    const std::int32_t radarEventType = arguments[1];
    if (object == nullptr || radarEventType <= RADAR_EVENT_INVALID || radarEventType >= RADAR_EVENT_NUM_EVENTS) {
        return 0;
    }
    const Coord3D& position = *object->getPosition();
    if (TheGlobalData != nullptr && TheGlobalData->m_headless) {
        fprintf(stderr,
                "TEST_MAP radar_event frame=%u type=%s x=%d y=%d object=%u\n",
                TheGameLogic->getFrame(),
                std::string(
                    etg::radarEventTypeNames.at(static_cast<std::size_t>(radarEventType - RADAR_EVENT_CONSTRUCTION)))
                    .c_str(),
                int(position.x),
                int(position.y),
                unsigned(object->getID()));
    }
    // -replayTrace: a "radar" line.
    if (TheReplayTrace->isOn()) {
        TheReplayTrace->radarEvent(
            *object,
            etg::radarEventTypeNames.at(static_cast<std::size_t>(radarEventType - RADAR_EVENT_CONSTRUCTION)));
    }
    if (TheRadar != nullptr) {
        TheRadar->createEvent(&position, static_cast<RadarEventType>(radarEventType));
    }
    return 0;
}

std::int32_t EndTriggerFunctions::objectNamed(const etg::Program& program, std::span<const std::int32_t> arguments) {
    const std::string& name = program.textConstants.at(static_cast<std::size_t>(arguments[0])).utf8;
    if (TheScriptEngine == nullptr || name == THIS_OBJECT) {
        return etg::noObjectValue;
    }
    const Object* object = TheScriptEngine->getUnitNamed(AsciiString(name.c_str()));
    if (object == nullptr) {
        return etg::noObjectValue;
    }
    return static_cast<std::int32_t>(object->getID());
}

std::int32_t EndTriggerFunctions::objectPosition(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Object* object = this->objectOf(arguments[0]);
    if (object == nullptr) {
        return etg::noPositionValue;
    }
    // Whole world units, truncated toward zero like area.contains (END-TRIGGERS-DESIGN.md 9.2).
    const Coord3D* position = object->getPosition();
    return etg::Position::clamped(static_cast<std::int64_t>(position->x), static_cast<std::int64_t>(position->y))
        .cell();
}

std::int32_t EndTriggerFunctions::objectFacingAngle(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Object* object = this->objectOf(arguments[0]);
    if (object == nullptr) {
        return 0;
    }
    // Radians times 2^16 (exact for a float), cut toward zero like every engine float (END-TRIGGERS-DESIGN.md 9.2); an
    // orientation is within -pi .. pi, so it fits.
    return static_cast<std::int32_t>(object->getOrientation() * static_cast<Real>(etg::fixedOne));
}

std::int32_t EndTriggerFunctions::objectCurrentWaypoint(const etg::Program&, std::span<const std::int32_t> arguments) {
    // The AI state machine is read through the object as the engine keeps it (its states are reached only so).
    Object* object = TheGameLogic->findObjectByID(static_cast<ObjectID>(arguments[0]));
    if (object == nullptr) {
        return etg::noPositionValue;
    }
    AIUpdateInterface* aiUpdateInterface = object->getAIUpdateInterface();
    if (aiUpdateInterface == nullptr) {
        return etg::noPositionValue;
    }
    if (const Waypoint* waypoint = aiUpdateInterface->getFollowedPathWaypoint()) {
        return this->waypointPosition(*waypoint);
    }
    return etg::noPositionValue;
}

UnicodeString EndTriggerFunctions::text(const etg::Program& program, std::int32_t textIndex) const {
    const etg::TextConstant& textConstant = program.textConstants.at(static_cast<std::size_t>(textIndex));
    if (textConstant.textKind == etg::TextKind::label && TheGameText != nullptr) {
        bool exists = false;
        UnicodeString labelText = TheGameText->fetch(AsciiString(textConstant.utf8.c_str()), &exists);
        if (exists) {
            return labelText;
        }
    }
    // The font code takes 16 bits on every platform: a character above U+FFFF becomes U+FFFD, as the
    // map strings do (GameTextManager::initMapStrings).
    UnicodeString result;
    for (std::size_t offset = 0; offset < textConstant.utf8.size();) {
        const char32_t character = end_map::nextUtf8CodePoint(textConstant.utf8, offset);
        if (character <= 0xFFFF) {
            result.concat(WideChar(character));
        } else {
            result.concat(WideChar(0xFFFD));
        }
    }
    return result;
}

std::int32_t EndTriggerFunctions::createObject(const etg::Program&, std::span<const std::int32_t> arguments) {
    const ThingTemplate* thingTemplate = this->objectTypeOf(arguments[0]);
    Player* owningPlayer = this->playerOf(arguments[1]);
    const std::int32_t positionCell = arguments[2];
    if (thingTemplate == nullptr || owningPlayer == nullptr || positionCell == etg::noPositionValue) {
        return INVALID_ID;
    }
    Team* defaultTeam = owningPlayer->getDefaultTeam();
    if (defaultTeam == nullptr) {
        return INVALID_ID;
    }
    // A structure starts under construction, as BuildAssistant::buildObjectNow makes one, so that joining the team
    // gives no power yet: completing it below does, once.
    const bool structure = thingTemplate->isKindOf(KINDOF_STRUCTURE);
    ObjectStatusMaskType startingStatus;
    if (structure) {
        startingStatus.set(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNDER_CONSTRUCTION));
    }
    Object* createdObject = TheThingFactory->newObject(thingTemplate, defaultTeam, startingStatus);
    if (createdObject == nullptr) {
        return INVALID_ID;
    }
    // On the ground at the point, facing angle 0, as ScriptActions::doCreateObject places one. A building stands
    // exactly there; anything else at the free spot nearest to it (freeSpotAround), so that units created at one point
    // do not stand on each other.
    const etg::Position position = etg::Position::ofCell(positionCell);
    Coord3D groundPosition;
    groundPosition.x = static_cast<Real>(position.x);
    groundPosition.y = static_cast<Real>(position.y);
    groundPosition.z = TheTerrainLogic->getGroundHeight(groundPosition.x, groundPosition.y);
    if (!structure) {
        groundPosition = this->freeSpotAround(groundPosition, *createdObject);
    }
    createdObject->setPosition(&groundPosition);
    createdObject->setOrientation(0.0f);
    TheAI->pathfinder()->addObjectToPathfindMap(createdObject);
    this->completeCreatedObject(*owningPlayer, *createdObject);
    // The partition cells now, not at the end of the frame (PartitionManager::update): the next object created in this
    // frame finds this one in them (freeSpotAround). The partition update still makes its collision check.
    if (PartitionData* partitionData = createdObject->friend_getPartitionData()) {
        partitionData->friend_updateCellsTouched();
    }
    // Creation is another time this is called (buildObjectNow): the object now looks.
    createdObject->handlePartitionCellMaintenance();
    return static_cast<std::int32_t>(createdObject->getID());
}

Coord3D EndTriggerFunctions::freeSpotAround(const Coord3D& point, const Object& createdObject) const {
    // Rings around the point a spacing apart, each sampled a spacing apart along it, from the east counterclockwise:
    // the point itself when it is free, then the nearest free spot of the first ring that has one.
    const Real spacing = freeSpotSpacingInRadii * createdObject.getGeometryInfo().getMajorRadius();
    if (spacing <= 0.0f) {
        return point;
    }
    for (Real ringRadius = 0.0f; ringRadius <= freeSpotSearchRadius; ringRadius += spacing) {
        Int samples = 1;
        if (ringRadius > 0.0f) {
            samples = std::max<Int>(1, REAL_TO_INT_FLOOR(TWO_PI * ringRadius / spacing));
        }
        for (Int sample = 0; sample < samples; ++sample) {
            const Real angle = TWO_PI * static_cast<Real>(sample) / static_cast<Real>(samples);
            Coord3D candidate = point;
            candidate.x += ringRadius * Cos(angle);
            candidate.y += ringRadius * Sin(angle);
            if (std::optional<Coord3D> freeSpot = this->freeSpotAt(candidate, createdObject, spacing)) {
                return *freeSpot;
            }
        }
    }
    return point;
}

std::optional<Coord3D>
EndTriggerFunctions::freeSpotAt(const Coord3D& candidate, const Object& createdObject, Real spacing) const {
    // The engine's test of a spot (PartitionManager::findPositionAround at this spot only, as a crate places its
    // units): passable ground, not in the water, not on a cliff, inside no object.
    FindPositionOptions findPositionOptions;
    findPositionOptions.minRadius = 0.0f;
    findPositionOptions.maxRadius = 0.0f;
    findPositionOptions.startAngle = 0.0f;
    findPositionOptions.ignoreObject = &createdObject;
    Coord3D groundSpot;
    if (!ThePartitionManager->findPositionAround(&candidate, &findPositionOptions, &groundSpot)) {
        return std::nullopt;
    }
    // And no other object's centre within the spacing.
    SimpleObjectIterator* nearbyObjects =
        ThePartitionManager->iterateObjectsInRange(&groundSpot, spacing, FROM_CENTER_2D);
    MemoryPoolObjectHolder nearbyObjectsHolder(nearbyObjects);
    for (Object* nearbyObject = nearbyObjects->first(); nearbyObject != nullptr; nearbyObject = nearbyObjects->next()) {
        if (nearbyObject != &createdObject) {
            return std::nullopt;
        }
    }
    return groundSpot;
}

void EndTriggerFunctions::completeCreatedObject(Player& owningPlayer, Object& createdObject) const {
    if (createdObject.isKindOf(KINDOF_STRUCTURE)) {
        owningPlayer.onStructureCreated(nullptr, &createdObject);
        // Complete, as a dozer completes a building: its construction status cleared, then the player's completion
        // (its power, the pathfinding footprint, the AI and the scripts told, counted as built), free: no money spent.
        createdObject.clearStatus(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNDER_CONSTRUCTION));
        owningPlayer.onStructureConstructionComplete(nullptr, createdObject, StructureCompletionScore::builtFree);
    } else {
        // Counts it as built and tells the scripts and the AI (a unit made by no factory, like the starting units).
        owningPlayer.onUnitCreated(nullptr, &createdObject);
    }
    // The game side of the create modules, as for a produced or built object.
    for (BehaviorModule** module = createdObject.getBehaviorModules(); *module; ++module) {
        if (CreateModuleInterface* create = (*module)->getCreate()) {
            create->onBuildComplete();
        }
    }
}

std::int32_t EndTriggerFunctions::defeatPlayer(const etg::Program&, std::span<const std::int32_t> arguments) {
    if (Player* defeatedPlayer = this->playerOf(arguments[0]);
        defeatedPlayer != nullptr && TheVictoryConditions != nullptr) {
        TheVictoryConditions->defeat(*defeatedPlayer);
    }
    return 0;
}

std::int32_t EndTriggerFunctions::orderAttack(const etg::Program&, std::span<const std::int32_t> arguments) {
    this->endTriggerOrders.add(EndTriggerOrder{.orderKind = EndTriggerOrderKind::attack,
                                               .objectValue = arguments[0],
                                               .targetValue = arguments[1]});
    return 0;
}

std::int32_t EndTriggerFunctions::orderStop(const etg::Program&, std::span<const std::int32_t> arguments) {
    this->endTriggerOrders.add(EndTriggerOrder{.orderKind = EndTriggerOrderKind::stop, .objectValue = arguments[0]});
    return 0;
}

std::int32_t EndTriggerFunctions::orderMoveTo(const etg::Program&, std::span<const std::int32_t> arguments) {
    this->endTriggerOrders.add(EndTriggerOrder{.orderKind = EndTriggerOrderKind::moveTo,
                                               .objectValue = arguments[0],
                                               .positionCell = arguments[1]});
    return 0;
}

std::int32_t EndTriggerFunctions::playerSide(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Player* sidePlayer = this->playerOf(arguments[0]);
    if (sidePlayer == nullptr) {
        return -1;
    }
    return this->sideOf(sidePlayer->getSide().str());
}

std::int32_t EndTriggerFunctions::playerDifficulty(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Player* difficultyPlayer = this->playerOf(arguments[0]);
    if (difficultyPlayer == nullptr) {
        return -1;
    }
    return difficultyPlayer->getPlayerDifficulty();
}

std::int32_t EndTriggerFunctions::playerLevel(const etg::Program&, std::span<const std::int32_t> arguments) {
    if (const Player* levelPlayer = this->playerOf(arguments[0])) {
        return levelPlayer->getRankLevel();
    }
    return 0;
}

std::int32_t EndTriggerFunctions::setObjectMaxHealth(const etg::Program&, std::span<const std::int32_t> arguments) {
    // The body is changed through the object as the engine keeps it.
    Object* object = TheGameLogic->findObjectByID(static_cast<ObjectID>(arguments[0]));
    if (object == nullptr) {
        return 0;
    }
    BodyModuleInterface* bodyModule = object->getBodyModule();
    if (bodyModule == nullptr) {
        return 0;
    }
    // The bonus of the veterancy the object has now on top (GameData.ini HealthBonus_Veteran ...): a later veterancy
    // multiplies the maximum by its own bonus over this one (ActiveBody::onVeterancyLevelChanged).
    const Real veterancyHealthBonus = TheGlobalData->m_healthBonus[object->getVeterancyLevel()];
    bodyModule->setMaxHealth(static_cast<Real>(arguments[1]) * veterancyHealthBonus, PRESERVE_RATIO);
    return 0;
}

std::int32_t EndTriggerFunctions::setObjectDamageBonus(const etg::Program&, std::span<const std::int32_t> arguments) {
    if (Object* object = TheGameLogic->findObjectByID(static_cast<ObjectID>(arguments[0]))) {
        object->setTriggerDamageBonusPercent(arguments[1]);
    }
    return 0;
}

std::int32_t EndTriggerFunctions::addPlayerMoney(const etg::Program&, std::span<const std::int32_t> arguments) {
    Player* moneyPlayer = this->playerOf(arguments[0]);
    if (moneyPlayer == nullptr) {
        return 0;
    }
    // As EA's PLAYER_GIVE_MONEY (ScriptActions::doGiveMoney): a deposit with the money sound, a negative amount
    // withdrawn down to 0.
    Money* money = moneyPlayer->getMoney();
    if (money == nullptr) {
        return 0;
    }
    const std::int32_t amount = arguments[1];
    if (amount < 0) {
        money->withdraw(static_cast<UnsignedInt>(-static_cast<std::int64_t>(amount)));
    } else {
        money->deposit(static_cast<UnsignedInt>(amount));
    }
    return 0;
}

std::int32_t EndTriggerFunctions::objectItemCharges(const etg::Program& program,
                                                    std::span<const std::int32_t> arguments) {
    const Object* object = this->objectOf(arguments[0]);
    const InventoryBehavior* inventory = object != nullptr ? object->getInventory() : nullptr;
    if (inventory == nullptr || TheUpgradeCenter == nullptr) {
        return 0;
    }
    const UpgradeTemplate* itemUpgrade =
        TheUpgradeCenter->findUpgrade(this->textConstantOf(program, arguments[1]).c_str());
    if (itemUpgrade == nullptr) {
        return 0;
    }
    const std::optional<Int> charges = inventory->getInventory().getCharges(itemUpgrade);
    if (!charges.has_value()) {
        return 0;
    }
    return std::max<std::int32_t>(charges.value(), 1);
}

std::int32_t EndTriggerFunctions::takePlayerInventory(const etg::Program&, std::span<const std::int32_t> arguments) {
    Player* inventoryPlayer = this->playerOf(arguments[0]);
    const Object* object = this->objectOf(arguments[1]);
    if (inventoryPlayer == nullptr || object == nullptr) {
        return 0;
    }
    if (InventoryBehavior* inventoryBehavior = object->getInventory()) {
        inventoryPlayer->storeInventoryItems(inventoryBehavior->takeItems());
    }
    return 0;
}

std::int32_t EndTriggerFunctions::givePlayerInventory(const etg::Program&, std::span<const std::int32_t> arguments) {
    Player* inventoryPlayer = this->playerOf(arguments[0]);
    const Object* object = this->objectOf(arguments[1]);
    if (inventoryPlayer == nullptr || object == nullptr) {
        return 0;
    }
    if (InventoryBehavior* inventoryBehavior = object->getInventory()) {
        inventoryPlayer->storeInventoryItems(inventoryBehavior->giveItems(inventoryPlayer->takeStoredInventoryItems()));
    }
    return 0;
}

std::int32_t EndTriggerFunctions::playerMoney(const etg::Program&, std::span<const std::int32_t> arguments) {
    const Player* moneyPlayer = this->playerOf(arguments[0]);
    if (moneyPlayer == nullptr) {
        return 0;
    }
    if (const Money* money = moneyPlayer->getMoney()) {
        // The money is unsigned: more than the largest integer of the triggers is that integer.
        const UnsignedInt amount = money->countMoney();
        return static_cast<std::int32_t>(std::min<UnsignedInt>(amount, std::numeric_limits<std::int32_t>::max()));
    }
    return 0;
}

std::int32_t EndTriggerFunctions::setPlayerCashBounty(const etg::Program&, std::span<const std::int32_t> arguments) {
    if (Player* bountyPlayer = this->playerOf(arguments[0])) {
        bountyPlayer->setCashBounty(static_cast<Real>(arguments[1]) / 100.0f);
    }
    return 0;
}

std::int32_t EndTriggerFunctions::playersAreAllies(const etg::Program&, std::span<const std::int32_t> arguments) {
    // VictoryConditions' areAllies: two different players, each ALLIES to the other's default team.
    const Player* firstPlayer = this->playerOf(arguments[0]);
    const Player* secondPlayer = this->playerOf(arguments[1]);
    if (firstPlayer == nullptr || secondPlayer == nullptr || firstPlayer == secondPlayer) {
        return 0;
    }
    if (firstPlayer->getRelationship(secondPlayer->getDefaultTeam()) == ALLIES &&
        secondPlayer->getRelationship(firstPlayer->getDefaultTeam()) == ALLIES) {
        return 1;
    }
    return 0;
}

std::int32_t EndTriggerFunctions::sideOf(std::string_view side) const {
    if (side.empty() || ThePlayerTemplateStore == nullptr) {
        return -1;
    }
    for (Int index = 0; index < ThePlayerTemplateStore->getPlayerTemplateCount(); ++index) {
        const PlayerTemplate* playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(index);
        if (playerTemplate != nullptr && std::string_view(playerTemplate->getSide().str()) == side) {
            return index;
        }
    }
    return -1;
}

std::int32_t EndTriggerFunctions::orderAttackMoveTo(const etg::Program&, std::span<const std::int32_t> arguments) {
    this->endTriggerOrders.add(EndTriggerOrder{.orderKind = EndTriggerOrderKind::attackMoveTo,
                                               .objectValue = arguments[0],
                                               .positionCell = arguments[1]});
    return 0;
}

std::int32_t EndTriggerFunctions::orderAttackMovePath(const etg::Program& program,
                                                      std::span<const std::int32_t> arguments) {
    const std::string& name = program.textConstants.at(static_cast<std::size_t>(arguments[1])).utf8;
    this->endTriggerOrders.add(EndTriggerOrder{.orderKind = EndTriggerOrderKind::attackMovePath,
                                               .objectValue = arguments[0],
                                               .pathWaypoint = this->findWaypoint(name)});
    return 0;
}

std::int32_t EndTriggerFunctions::playSound(const etg::Program& program, std::span<const std::int32_t> arguments) {
    this->endTriggerClientEffects.playSound(this->textConstantOf(program, arguments[0]));
    return 0;
}

std::int32_t EndTriggerFunctions::playSoundForPlayer(const etg::Program& program,
                                                     std::span<const std::int32_t> arguments) {
    this->endTriggerClientEffects.playSoundForPlayer(this->textConstantOf(program, arguments[0]), arguments[1]);
    return 0;
}

std::int32_t EndTriggerFunctions::playSoundAt(const etg::Program& program, std::span<const std::int32_t> arguments) {
    this->endTriggerClientEffects.playSoundAt(this->textConstantOf(program, arguments[0]), arguments[1]);
    return 0;
}

std::int32_t EndTriggerFunctions::playMusic(const etg::Program& program, std::span<const std::int32_t> arguments) {
    this->endTriggerClientEffects.playMusic(this->textConstantOf(program, arguments[0]));
    return 0;
}

std::int32_t EndTriggerFunctions::restoreMusic(const etg::Program&, std::span<const std::int32_t>) {
    this->endTriggerClientEffects.restoreMusic();
    return 0;
}

std::int32_t EndTriggerFunctions::moveCamera(const etg::Program&, std::span<const std::int32_t> arguments) {
    this->endTriggerClientEffects.moveCamera(arguments[0], arguments[1], arguments[2], arguments[3], arguments[4]);
    return 0;
}

std::int32_t EndTriggerFunctions::selectObject(const etg::Program& program, std::span<const std::int32_t> arguments) {
    if (this->objectOf(arguments[0]) == nullptr) {
        this->endTriggerClientEffects.selectObject(0, -1);
        return 0;
    }
    this->endTriggerClientEffects.selectObject(arguments[0], this->objectControllingPlayer(program, arguments));
    return 0;
}

const std::string& EndTriggerFunctions::textConstantOf(const etg::Program& program, std::int32_t textIndex) const {
    return program.textConstants.at(static_cast<std::size_t>(textIndex)).utf8;
}

Player* EndTriggerFunctions::playerOf(std::int32_t playerIndex) const {
    if (ThePlayerList == nullptr || playerIndex < 0 || playerIndex >= ThePlayerList->getPlayerCount()) {
        return nullptr;
    }
    return ThePlayerList->getNthPlayer(playerIndex);
}
