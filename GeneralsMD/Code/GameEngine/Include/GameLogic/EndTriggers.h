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

#include "Common/GameType.h"
#include "Common/Snapshot.h"
#include "GameLogic/EndTriggerClientEffects.h"
#include "GameLogic/EndTriggerClientServicesImpl.h"
#include "GameLogic/EndTriggerFunctions.h"
#include "GameLogic/EndTriggerOrders.h"

#include "end_map/map_content.h"
#include "end_triggers/event_responses.h"
#include "end_triggers/function_id.h"
#include "end_triggers/function_table.h"
#include "end_triggers/links.h"
#include "end_triggers/pass_result.h"
#include "end_triggers/process.h"
#include "end_triggers/program.h"
#include "end_triggers/runtime_error_kind.h"
#include "end_triggers/runtime_error_printer.h"
#include "end_triggers/save_refusal.h"
#include "end_triggers/saved_process.h"
#include "end_triggers/suspended_run.h"
#include "end_triggers/trigger_failure.h"
#include "end_triggers/virtual_machine.h"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

class DamageInfo;
class Object;
class Player;

// TheEndTriggers: the END triggers of the map being played
// (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 4, 9, 10). The map load compiles the trigger rows of
// TheEndMap after the INI layer and the terrain (object types and areas exist then), links them after
// TheScriptEngine->newMap() (the players exist) and starts the process; ScriptEngine::update runs one
// pass per logic frame right after the EA scripts (map.init, time.every). The object events are raised
// where the engine itself makes the change, and their triggers run at once (END-TRIGGERS-DESIGN.md
// 9.1): Object::onDie raises object.did_die (dead, the kill counted, still whole on the map),
// GameLogic::destroyObject object.will_destroy first and object.did_destroy last (DESTROYED, deleted
// at the end of the frame), Object::attemptDamage object.did_take_damage last (its health went down), the
// attack-move states (AIAttackMoveToState, AIAttackFollowWaypointPathState) object.did_finish_fight (the fight on the
// way is over and the object goes on with its order), Player::setRankLevel player.did_gain_level (the player's
// general's level went up by one), GameLogic::onPurchaseItem object.did_buy_item (a hero got a bought item).
// A map without trigger rows (every EA map) has no END triggers: nothing runs, nothing is added to
// the logic CRC.
//
// Determinism: the program is the same on every client, the pass has a fixed place in the frame,
// Object::onDie and GameLogic::destroyObject run in game logic only, in the same order on every
// client, the virtual machine computes in integers only and the engine functions read logic state
// only. No object event is raised while there is no game to raise it in: before link(), after
// reset() (GameLogic::reset resets the triggers before it destroys every object, and so does the
// engine's shutdown, which resets GameLogic first) and while a save game loads (the map's bridges and
// walls are destroyed and loaded again then: GameLogic::prepareLogicForObjectLoad). The process (variables,
// on/off, failed marks) and the live deposit table are in the logic CRC under their own marker, and
// the process is saved (CHUNK_EndTriggers) keyed by names, so that a save outlives a new build of the
// compiler or the virtual machine (etg::ProcessMapper, EndTriggers::xfer). Runtime errors are
// reported as client output only (stderr once per trigger and kind, a red line on screen in a test
// play); the failed mark is logic state.
class EndTriggers : public Snapshot {
  public:
    // Reads, checks and compiles the map's trigger rows. A row that does not read, or a checker error,
    // ends the map load like a malformed map.ini (10.1, 10.2): an INIException with the map, the
    // trigger and the line.
    void compile(const end_map::MapContent& mapContent, std::string_view mapPath);

    // Links the program to this game and starts the process (the start values are applied).
    void link();

    // The pass of the current logic frame.
    void update();

    // An object did die (Object::onDie, before its die modules): the object.did_die triggers run now,
    // with the object as event.object(), the damage's source as event.killer(), its death type as
    // event.death_type() and whether noteScoredKill() was told of this death as event.kill_scored().
    void raiseObjectDidDie(const Object& object, const DamageInfo& damageInfo);

    // Object::attemptDamage, at its end, when the body dealt damage
    // (more than 0, not healing): the object.did_take_damage triggers run now, with the object as
    // event.object(), the damage's source as event.attacker() and its player as
    // event.attacking_player(). Nothing at all when no trigger listens to the event: it comes with every
    // hit of every battle.
    void raiseObjectDidTakeDamage(const Object& object, const DamageInfo& damageInfo);

    // An attack-move state's fight is over and no new target is in sight (AIAttackMoveToState::update,
    // AIAttackFollowWaypointPathState::update, right after EA's way back to the order is computed): the
    // object.did_finish_fight triggers run now, with the object as event.object(). Nothing at all when no trigger
    // listens to the event: it comes after every fight of every attack-move.
    void raiseObjectDidFinishFight(const Object& object);

    // Player::setRankLevel, once per level it gains (the player's general's experience reached it): the
    // player.did_gain_level triggers run now, with the player as event.player() and the new level already the
    // player's. Nothing while a save game loads (it sets the saved level without this) or when the level goes down.
    void raisePlayerDidGainLevel(const Player& player);

    // GameLogic::onPurchaseItem, once a purchase is paid and the item is in the hero's inventory: the
    // object.did_buy_item triggers run now, with the hero as event.object().
    void raiseObjectDidBuyItem(const Object& hero);

    // GameLogic::destroyObject, before it does anything: the object.will_destroy triggers run now.
    void raiseObjectWillDestroy(const Object& object);

    // GameLogic::destroyObject, at its end (the object is DESTROYED): the object.did_destroy triggers
    // run now.
    void raiseObjectDidDestroy(const Object& object);

    // Object::scoreTheKill: the killer's ScoreKeeper counted the victim as destroyed
    // (ScoreKeeper::addObjectDestroyed). The victim's death that follows in this frame (every caller
    // kills or destroys the victim right after) gives event.kill_scored() true; any death takes the
    // note, so it never outlives the next one.
    void noteScoredKill(const Object& victim);

    // The orders the triggers gave (EndTriggerOrders), given now: GameLogic::update calls it right after the script
    // engine's update and at the end of the logic frame.
    void giveOrders();

    void reset();

    // What the triggers make this computer hear and see (the sounds, the music, the camera): the script engine asks
    // it about the background music, the save keeps its track (CHUNK_EndTriggerMusic).
    EndTriggerClientEffects& clientEffects();

    // Whether the map being played has END triggers.
    bool isActive() const;

    // -headless -testMap: the process as TEST_MAP lines (the variables, each trigger's state, each run that waits).
    void printTestLines() const;

    // The logic CRC: the process, the runs that wait when there are any, and the live deposit table (only called when
    // active).
    void crc(Xfer* xfer) override;

    // Save games: whether there are triggers, then the process as records of named fields (etg::SavedRecord)
    // with the hash of the program that ran it. A load of any older version runs its migrations
    // (etg::SavedProcessMigrator), then restores the state by name into the program compiled now from the
    // save's own trigger set, over the new game's process; what does not load is refused (the reason in the
    // log, SaveLoadFailureReason for the player).
    void xfer(Xfer* xfer) override;

    void loadPostProcess() override;

  private:
    // The Xfer by reference (the Snapshot overrides take the pointer).
    // The process by place: the logic CRC and the save layout of version 2.
    void xferProcess(Xfer& xfer, etg::Process& process) const;

    // A load of the fixed layout of save version 3 (by names, the enumerations as numbers).
    void readVersion3Process(Xfer& xfer, etg::SavedProcess& savedProcess) const;

    // A text of any length: its byte count, then its bytes.
    void xferText(Xfer& xfer, std::string& text) const;

    // A save whose trigger state cannot be loaded: the reason on stderr, the player's message
    // (SaveLoadFailureReason), and the load fails.
    [[noreturn]] void refuseSave(const etg::SaveRefusal& saveRefusal) const;

    // Sanity limits of what a save may hold (a broken file must not allocate gigabytes).
    static constexpr UnsignedInt maximumSavedCount = 1u << 20;

    static constexpr UnsignedInt maximumSavedTextLength = 1u << 20;

    void report(const etg::TriggerFailure& triggerFailure);

    // Every failure of a pass or of a raised event.
    void report(const etg::PassResult& passResult);

    void reportStartError(const etg::RuntimeError& runtimeError);

    // -replayTrace: the process after the triggers ran.
    void traceProcess() const;

    // -headless: a TEST_MAP trigger_resumed line for each run that waits and that this frame's pass resumes.
    void printResumedRuns(UnsignedInt frame) const;

    // The line path of the wait a run waits at (actions/1).
    std::string waitLinePath(const etg::SuspendedRun& suspendedRun) const;

    // The logic CRC of the runs that wait (trigger, place, frame, responses), in their order.
    void crcSuspendedRuns(Xfer& xfer) const;

    // Whether an object event may run triggers now: the process is started and no save game loads.
    bool canRaiseObjectEvents() const;

    // An engine event raised now: its triggers run, their failures are reported. A -headless game first
    // prints it as a TEST_MAP object_event line (client output, for the tests).
    void raise(etg::FunctionId eventFunctionId, const Object& object, const etg::EventResponses& eventResponses);

    // The triggers of an engine event run now, their failures are reported (raise and the player events).
    void runEvent(etg::FunctionId eventFunctionId, const etg::EventResponses& eventResponses);

    // The INIException of a refused trigger set, after the [EndTriggers] ERROR line on stderr.
    [[noreturn]] void refuse(std::string_view message) const;

    std::optional<etg::Program> program;

    std::string programHash;

    etg::Links links;

    etg::Process process;

    // Whether the process is started (link()): an event raised before has no process to run on.
    bool started = false;

    // Before endTriggerFunctions, which keeps references to them.
    EndTriggerOrders endTriggerOrders;

    EndTriggerClientServicesImpl endTriggerClientServicesImpl;

    EndTriggerClientEffects endTriggerClientEffects{this->endTriggerClientServicesImpl};

    EndTriggerFunctions endTriggerFunctions{this->endTriggerOrders, this->endTriggerClientEffects};

    etg::VirtualMachine virtualMachine;

    etg::RuntimeErrorPrinter runtimeErrorPrinter;

    std::string mapPath;

    // What was reported already: a trigger (or the start values) and the kind of error.
    std::set<std::pair<std::int64_t, etg::RuntimeErrorKind>> reportedErrors;

    // Whether a trigger listens to the engine event (compile()): the frequent ones (object.did_take_damage,
    // object.did_finish_fight) are raised only then.
    bool listensTo(etg::FunctionId eventFunctionId) const;

    // The engine events some trigger listens to (compile()).
    std::set<etg::FunctionId> listenedEvents;

    // The last noteScoredKill(): the victim and the logic frame (INVALID_ID: none). Not saved, not in the
    // CRC: it is taken by the death that follows at once, and a note left from an earlier frame is never
    // taken (a game loaded from a save has none, which answers the same).
    ObjectID scoredKillVictimID = INVALID_ID;

    UnsignedInt scoredKillFrame = 0;

    const etg::FunctionId objectDidDieID = etg::builtInFunctionTable().findFunction("object.did_die").value();

    const etg::FunctionId objectWillDestroyID = etg::builtInFunctionTable().findFunction("object.will_destroy").value();

    const etg::FunctionId objectDidDestroyID = etg::builtInFunctionTable().findFunction("object.did_destroy").value();

    const etg::FunctionId objectDidTakeDamageID =
        etg::builtInFunctionTable().findFunction("object.did_take_damage").value();

    const etg::FunctionId objectDidFinishFightID =
        etg::builtInFunctionTable().findFunction("object.did_finish_fight").value();

    const etg::FunctionId playerDidGainLevelID =
        etg::builtInFunctionTable().findFunction("player.did_gain_level").value();

    const etg::FunctionId objectDidBuyItemID = etg::builtInFunctionTable().findFunction("object.did_buy_item").value();
};

extern EndTriggers* TheEndTriggers;
