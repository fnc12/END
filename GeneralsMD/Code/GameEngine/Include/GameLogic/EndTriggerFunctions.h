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

#include "Lib/BaseType.h"

#include "end_triggers/engine_functions.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

class EndTriggerClientEffects;
class EndTriggerOrders;
class Object;
class Player;
class PolygonTrigger;
class ThingTemplate;
class UnicodeString;
class Waypoint;

// The engine's implementations of the END trigger function table
// (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 4, 11, 13): areas, objects, players, object types, the oil
// actions, messages, radar events, the players of objects, the placed objects by name, the positions of waypoints
// and objects, the objects triggers create, the defeat of a player, the orders (kept in EndTriggerOrders until the
// engine gives them), the players' sides, difficulties and alliances, what one computer hears and sees (the sounds, the
// music and the camera: EndTriggerClientEffects) and the live value behind DepositAmount (the live deposit table). Each
// entry of
// the table that the trigger library does not compute itself is paired with its implementation by
// its id when the object is made; missingImplementations() names an entry without one (the headless
// test map prints it, and a debug build stops).
//
// Values are int32 cells: an area is its 1-based index in the areas linked this game (0: none), an
// object type its 1-based index in the types linked (0: every type), an object its object ID (one that no
// longer resolves is no object), a player its player index (-1: none), a KindOf, an ObjectStatus, a
// DeathType, a RadarEventType or a difficulty the engine's enumerator (KindOfType, ObjectStatusTypes, DeathType,
// RadarEventType, GameDifficulty; -1: a name the engine does not have, which the checker never lets through), a side
// the index in ThePlayerTemplateStore of the first PlayerTemplate with that Side (-1: no side; the neutral player's).
//
// An object of object.did_destroy is DESTROYED and is deleted at the end of the frame; until then
// GameLogic::findObjectByID still finds it, with its id, type, position and owner as they were. The
// functions read such an object, as the engine's own code may; none acts on it. The rule for every
// action on objects (object.create makes a new one and changes none; the orders when they are given): one that would
// change an object does nothing to a DESTROYED one, the way the engine does nothing more to it (GameLogic::destroyObject returns at once for one). Engine values of floats are
// truncated toward zero (a position becomes the integer coordinates PolygonTrigger works in). Names
// are looked up by walking the lists, never through NAMEKEY, so linking makes no name key.
class EndTriggerFunctions : public etg::EngineFunctions {
  public:
    // The orders the triggers give wait in endTriggerOrders; the sounds, the music and the camera go to
    // endTriggerClientEffects (both outlive this object).
    EndTriggerFunctions(EndTriggerOrders& endTriggerOrders, EndTriggerClientEffects& endTriggerClientEffects);

    // Forgets what was linked (a new map).
    void clear();

    std::int32_t link(const etg::LinkRequest& linkRequest) override;

    std::int32_t
    call(const etg::Program& program, etg::FunctionId functionId, std::span<const std::int32_t> arguments) override;

    std::optional<std::int32_t> readPredefinedVariable(std::size_t predefinedVariableIndex,
                                                       std::span<const std::int32_t> keys) override;

    bool writePredefinedVariable(std::size_t predefinedVariableIndex,
                                 std::span<const std::int32_t> keys,
                                 std::int32_t value) override;

    // Whether GameLogic::findObjectByID still finds the object (a DESTROYED one until the end of its frame).
    bool hasObject(std::int32_t objectId) override;

    // The ids of the table's entries the engine must implement and does not ("" when there are none).
    const std::string& missingImplementations() const;

    // The polygon trigger of that name on the map being played, null when there is none.
    const PolygonTrigger* findArea(std::string_view name) const;

    // The object template of that name, null when there is none.
    const ThingTemplate* findObjectType(std::string_view name) const;

    // Whether a placed object of the map being played has that name (its objectName in the map file).
    bool hasPlacedObjectNamed(std::string_view name) const;

    // The waypoint of that name on the map being played (TerrainLogic's, read before the triggers load), null
    // when there is none.
    const Waypoint* findWaypoint(std::string_view name) const;

    // The side value of a side name: the index in ThePlayerTemplateStore of the first PlayerTemplate whose Side it is,
    // -1 (no side) for "" and a name no template has.
    std::int32_t sideOf(std::string_view side) const;

    // The names of the engine's KindOf, ObjectStatus and DeathType that differ from the trigger
    // library's lists (kind_of_names.h, ...), as "KindOf,DeathType"; "" when all are the same.
    std::string checkEngineNames() const;

  private:
    using Implementation = std::int32_t (EndTriggerFunctions::*)(const etg::Program& program,
                                                                 std::span<const std::int32_t> arguments);

    using LinkImplementation = std::int32_t (EndTriggerFunctions::*)(const etg::LinkRequest& linkRequest);

    std::int32_t linkArea(const etg::LinkRequest& linkRequest);

    std::int32_t linkObjectType(const etg::LinkRequest& linkRequest);

    std::int32_t linkStartPlayer(const etg::LinkRequest& linkRequest);

    std::int32_t linkPlayer(const etg::LinkRequest& linkRequest);

    std::int32_t linkKindOf(const etg::LinkRequest& linkRequest);

    std::int32_t linkObjectStatus(const etg::LinkRequest& linkRequest);

    std::int32_t linkDeathType(const etg::LinkRequest& linkRequest);

    std::int32_t linkRadarEventType(const etg::LinkRequest& linkRequest);

    // waypoint: the waypoint's point cut to whole world units (etg::Position's cell), linked once per load.
    std::int32_t linkWaypoint(const etg::LinkRequest& linkRequest);

    // side: the side value of the name (sideOf).
    std::int32_t linkSide(const etg::LinkRequest& linkRequest);

    // difficulty: the GameDifficulty of the name (etg::difficultyNames), -1 for one the engine does not have.
    std::int32_t linkDifficulty(const etg::LinkRequest& linkRequest);

    std::int32_t areaContains(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t objectIsStructure(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t objectIsKindOf(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t objectTestStatus(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t startPlayer(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t player(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t setOilIncome(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t showOilIncome(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t hideOilIncome(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t messageToAll(const etg::Program& program, std::span<const std::int32_t> arguments);

    // radar.create_event: Radar::createEvent at the object's position.
    std::int32_t createRadarEvent(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.controlling_player: Object::getControllingPlayer's index.
    std::int32_t objectControllingPlayer(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.is_playable_side: Player::isPlayableSide.
    std::int32_t playerIsPlayableSide(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object_named: the ID of the object of that name now (ScriptEngine::getUnitNamed), no object when there is
    // none or it was destroyed; EA's "<This Object>" names no object here.
    std::int32_t objectNamed(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.position: the object's position now cut to whole world units (the rule of area.contains), no
    // position (etg::noPositionValue) when the object does not resolve.
    std::int32_t objectPosition(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.facing_angle: Object::getOrientation (radians) as a fixed cell, cut toward zero to its steps; 0.0 when the
    // object does not resolve.
    std::int32_t objectFacingAngle(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.current_waypoint: the waypoint the object's AI state walks to on its waypoint path
    // (AIStateMachine::getFollowedPathWaypoint) as waypoint links it (linkWaypoint), no position when the object does
    // not resolve, has no AI or follows no path.
    std::int32_t objectCurrentWaypoint(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.create: a new object of the type for the player at the point (a building exactly there, anything else
    // at the free spot nearest to it), complete and counted as built by nobody, free (no money spent); its object ID,
    // no object (INVALID_ID) for no player, no position or no type.
    std::int32_t createObject(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.defeat: VictoryConditions::defeat, the player loses in this frame's VictoryConditions::update (nothing for
    // no player and a player the victory conditions do not count).
    std::int32_t defeatPlayer(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.attack, object.stop, object.move_to: the order waits in endTriggerOrders for a safe point.
    std::int32_t orderAttack(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t orderStop(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t orderMoveTo(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.side: the side value of Player::getSide, no side (-1) for no player and the neutral player.
    std::int32_t playerSide(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.difficulty: Player::getPlayerDifficulty, -1 for no player.
    std::int32_t playerDifficulty(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.level: the player's general's level (Player::getRankLevel), 0 for no player.
    std::int32_t playerLevel(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.set_max_health: the object's body's maximum health (BodyModule::setMaxHealth, PRESERVE_RATIO) is the
    // health times its veterancy's health bonus (GlobalData::m_healthBonus, as ActiveBody::onVeterancyLevelChanged
    // gives it); nothing when the object does not resolve.
    std::int32_t setObjectMaxHealth(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.set_damage_bonus: Object::setTriggerDamageBonusPercent; nothing when the object does not resolve.
    std::int32_t setObjectDamageBonus(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.add_money: Money::deposit of the amount, Money::withdraw of a negative one (EA's
    // ScriptActions::doGiveMoney); nothing for no player.
    std::int32_t addPlayerMoney(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.money: Money::countMoney, 0 for no player.
    std::int32_t playerMoney(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.set_cash_bounty: Player::setCashBounty of the percent as a share (20 is 0.2); nothing for no player.
    std::int32_t setPlayerCashBounty(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.item_charges: ItemInventory::getCharges of the upgrade named by the text (TheUpgradeCenter), 1 for an
    // owned permanent item; 0 for no object, no inventory, no such upgrade or an item the object does not own.
    std::int32_t objectItemCharges(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.take_inventory: InventoryBehavior::takeItems of the object into Player::storeInventoryItems; nothing for
    // no player, no object or an object without an inventory.
    std::int32_t takePlayerInventory(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.give_inventory: the player's kept items (Player::takeStoredInventoryItems) to InventoryBehavior::giveItems
    // of the object, the items with no room kept again; nothing for no player, no object or an object without an
    // inventory.
    std::int32_t givePlayerInventory(const etg::Program& program, std::span<const std::int32_t> arguments);

    // player.are_allies: each player's relationship to the other's default team is ALLIES, as VictoryConditions asks
    // it (false for no player and for a player and himself).
    std::int32_t playersAreAllies(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.attack_move_to, object.attack_move_path (the waypoint found by its name now): the order waits in
    // endTriggerOrders for a safe point.
    std::int32_t orderAttackMoveTo(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t orderAttackMovePath(const etg::Program& program, std::span<const std::int32_t> arguments);

    // sound.play, sound.play_for, sound.play_at, music.play, music.restore, camera.move_to: endTriggerClientEffects with
    // the sound's or the track's name (a text constant of the program) and the other values as they come.
    std::int32_t playSound(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t playSoundForPlayer(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t playSoundAt(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t playMusic(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t restoreMusic(const etg::Program& program, std::span<const std::int32_t> arguments);

    std::int32_t moveCamera(const etg::Program& program, std::span<const std::int32_t> arguments);

    // object.select: endTriggerClientEffects with the object and its controlling player (object.controlling_player);
    // no object (0) and no player (-1) for an object that is gone.
    std::int32_t selectObject(const etg::Program& program, std::span<const std::int32_t> arguments);

    // The text of a text constant argument as it is (a name).
    const std::string& textConstantOf(const etg::Program& program, std::int32_t textIndex) const;

    // The game side of a made object, as for one built: a unit is created for the player, a structure is
    // completed (its power, the AI and the scripts told) and counted as built free (StructureCompletionScore::builtFree),
    // then the create modules' onBuildComplete.
    void completeCreatedObject(Player& owningPlayer, Object& createdObject) const;

    // Where object.create places an object that is not a building: the point itself when it is free, else the
    // nearest free spot around it (freeSpotAt), the point when there is none within freeSpotSearchRadius.
    Coord3D freeSpotAround(const Coord3D& point, const Object& createdObject) const;

    // The spot on the ground at the candidate when it is free for the object: the engine's test of a spot
    // (PartitionManager::findPositionAround, as a crate places its units) and no other object's centre within the
    // spacing; none otherwise.
    std::optional<Coord3D> freeSpotAt(const Coord3D& candidate, const Object& createdObject, Real spacing) const;

    // How far object.create looks for a free spot around its point (world units; as far as a unit rappelling into a
    // full building looks for a spot on the ground, AIRappelState).
    static constexpr Real freeSpotSearchRadius = 200.0f;

    // The spacing of object.create's free spots in the object's radii: EA's reinforcements stand that far apart
    // (ScriptActions::doCreateReinforcements, 2.25 major radii).
    static constexpr Real freeSpotSpacingInRadii = 2.25f;

    // A waypoint's point cut to whole world units (etg::Position's cell): waypoint and object.current_waypoint.
    std::int32_t waypointPosition(const Waypoint& waypoint) const;

    // The player of a player value (a player index), null when there is none.
    Player* playerOf(std::int32_t playerIndex) const;

    // The object of an object value (an object ID), DESTROYED ones included; null when it no longer
    // resolves.
    const Object* objectOf(std::int32_t objectID) const;

    // The player index of the player of a slot (0-based), -1 when there is none.
    std::int32_t playerOfSlot(std::int32_t slot) const;

    // The template of an object type value; null for every type (0).
    const ThingTemplate* objectTypeOf(std::int32_t objectType) const;

    // The name an income display is kept by: the type's name, "" for every type.
    std::string objectTypeName(std::int32_t objectType) const;

    // A text value: a plain text as it is, a label looked up in the map's and the game's strings
    // (the label itself when there is none).
    UnicodeString text(const etg::Program& program, std::int32_t textIndex) const;

    EndTriggerOrders& endTriggerOrders;

    EndTriggerClientEffects& endTriggerClientEffects;

    std::vector<Implementation> implementations;

    std::vector<LinkImplementation> linkImplementations;

    std::string missingIds;

    std::optional<std::size_t> depositAmountIndex;

    std::vector<std::reference_wrapper<const PolygonTrigger>> linkedAreas;

    std::vector<std::reference_wrapper<const ThingTemplate>> linkedObjectTypes;
};
