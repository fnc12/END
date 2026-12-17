/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include "Common/GameCommon.h"
#include "Common/GameType.h"
#include "Common/ReplayTraceOptions.h"
#include "GameLogic/ReplayTraceObjectState.h"
#include "GameLogic/ReplayTracePendingUpgrade.h"

#include "replay_trace/trace_writer.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class DamageInfo;
class GameMessage;
class Object;
class Player;
class PolygonTrigger;
class SpecialPowerTemplate;
class ThingTemplate;
class UpgradeTemplate;
struct Coord3D;
enum ScienceType CPP_11( : Int);

namespace etg {
    struct Process;
    struct Program;
}

// GeneralsX @feature fnc12 03/12/2026 TheReplayTrace: -replayTrace <file> writes what happens in a replay
// while it plays back (usually -headless -replay) into a SQLite database for people and AI agents to query
// (the tables: Core/Libraries/Source/ReplayTraceStore, src/schema.h; scripts/qa/replays/trace-replay-macos.sh,
// trace_summary.py, trace_text.py). Every event row has a "sequence": the order in which the engine saw the
// events. An object gets its "objects" row (type, owner, position) when it is first named or at the end of
// the frame it was created in, so its row always comes before the events that name it. Rows are committed
// once every few hundred frames.
//
// The trace only reads: no random numbers, no logic state written, no name keys made, no AIGroup created,
// no Squad pruned. The replay's CRCs are the same with and without it (the replay tests check this). When
// -replayTrace is not given, isOn() is false and every hook is one test of a flag.
class ReplayTrace {
  public:
    ~ReplayTrace();

    // Whether a trace is being written: the hooks check this first.
    bool isOn() const {
        return this->on;
    }

    // The trace is wanted (-replayTrace was given): GameLogic::startNewGame of a replay playback creates
    // the database and writes the meta rows, the map's areas (and terrain) and the players.
    void start();

    // GeneralsX @feature fnc12 04/12/2026 The replay starts from a saved game (Common/ReplayStart.h): right after
    // start(), the "start_frame" meta row, and the objects the save loaded get their rows at the end of the first
    // frame, as a new map's objects do; their frame is the start frame.
    void gameLoaded();

    // The replay ended (RecorderClass::stopPlayback): the end frame, the file is closed.
    void finish();

    // The end of a logic frame (GameLogic::update): the objects created in it, money and positions.
    void frameEnded(UnsignedInt frame);

    // A network command of a player as the logic executes it (GameLogic::processCommandList).
    void command(const GameMessage& gameMessage);

    void objectCreated(const Object& object);

    // GeneralsX @feature fnc12 11/12/2026 ActiveBody::attemptDamage, after the damage was applied: the attacker, the
    // damage type, the amount, what the victim's armor made of it (armorAdjustedAmount), what came off the health and
    // the health left ("damages"; the owner's playtest of 11/12/2026: how fast his ships died, hit by hit).
    void objectDamaged(const Object& object, const DamageInfo& damageInfo, Real armorAdjustedAmount, Real healthAfter);

    // Object::onDie: the victim, the killer (object and player), the death type, where, which areas.
    void objectDied(const Object& object, const DamageInfo& damageInfo);

    // GameLogic::destroyObject: an object leaves the world; a "removals" row when it did not die (sold,
    // removed by a script, ...).
    void objectDestroyed(const Object& object);

    // Object::setOrRestoreTeam: the controlling player may have changed (capture, defection).
    void objectTeamChanged(const Object& object, const Player* oldPlayer);

    // Player::onStructureConstructionComplete.
    void constructionCompleted(const Object& structure);

    // Player::addUpgrade with UPGRADE_STATUS_COMPLETE.
    void playerUpgradeCompleted(const Player& player, const UpgradeTemplate& upgradeTemplate);

    // Object::giveUpgrade.
    void objectUpgradeGiven(const Object& object, const UpgradeTemplate& upgradeTemplate);

    // Player::addScience (bought, granted or given by a rank).
    void scienceAdded(const Player& player, ScienceType science);

    // Player::setRankLevel.
    void rankChanged(const Player& player, Int rankLevel);

    // SpecialPowerModule::triggerSpecialPower: a special power fires (players' and AI's alike).
    void specialPowerTriggered(const Object& object,
                               const SpecialPowerTemplate& specialPowerTemplate,
                               const Coord3D* location);

    // Money::deposit and Money::withdraw.
    void moneyDeposited(Int playerIndex, UnsignedInt amount);

    void moneyWithdrawn(Int playerIndex, UnsignedInt amount);

    // After the END triggers ran (a pass, a raised event, the start): the variables and trigger states
    // that changed.
    void endTriggersRan(const etg::Program& program, const etg::Process& process);

    // An END trigger runtime error, as the game reports it (once per trigger and kind).
    void endTriggerError(std::string_view logLine);

    // radar.create_event of an END trigger.
    void radarEvent(const Object& object, std::string_view radarEventTypeName);

    // message.to_all of an END trigger.
    void triggerMessage(std::string_view text);

    // RecorderClass::handleCRCMessage: a compared CRC.
    void crcCompared(UnsignedInt frame, UnsignedInt gameCRC, UnsignedInt replayCRC);

    // VictoryConditions::update.
    void playerDefeated(const Player& player);

    void playerVictorious(const Player& player);

  private:
    std::int64_t nextSequence();

    std::int64_t currentFrame() const;

    void addMeta(std::string_view key, std::string_view value);

    void writeMap();

    void writeTerrain();

    void writePlayers();

    // The ObjectID the trace names an object by, its "objects" row first when it has none yet. A skipped
    // object (a projectile) is named by its producer; none when that is gone too.
    std::optional<std::int64_t> nameObject(const Object& object);

    std::optional<std::int64_t> nameObjectID(ObjectID objectID);

    std::optional<std::int64_t> playerIndexOf(const Player* player) const;

    ReplayTraceObjectState& stateOf(ObjectID objectID);

    bool isSkipped(const Object& object) const;

    // The "objects" row of a pending object (and the "object_types" rows of its template, the first time).
    void introduce(const Object& object);

    void describeTemplate(const ThingTemplate& thingTemplate);

    void writeMoney(UnsignedInt frame);

    void writePositions(UnsignedInt frame);
    void writeMovements(UnsignedInt frame);

    // The decoded text of a command argument and its typed row.
    std::string describeArgument(const GameMessage& gameMessage,
                                 Int argumentIndex,
                                 replay_trace::CommandArgumentRow& commandArgumentRow);

    ReplayTraceOptions replayTraceOptions;

    replay_trace::TraceWriter traceWriter;

    bool on = false;

    std::int64_t sequence = 0;

    std::vector<ReplayTraceObjectState> objectStates;

    std::vector<ObjectID> pendingObjects;

    std::vector<ReplayTracePendingUpgrade> pendingUpgrades;

    // The frame each object was created in, indexed by ObjectID (its "objects" row gives this frame).
    std::vector<UnsignedInt> createdFrames;

    // Indexed by ThingTemplate::getTemplateID.
    std::vector<bool> describedTemplates;

    // The map's areas (non-water polygon triggers); an area's id is its index + 1.
    std::vector<const PolygonTrigger*> areas;

    std::array<Int, MAX_PLAYER_COUNT> incomes{};

    std::array<Int, MAX_PLAYER_COUNT> spendings{};

    std::array<UnsignedInt, MAX_PLAYER_COUNT> lastMoney{};

    // The last written position of each object (-replayTracePositions), indexed by ObjectID.
    std::vector<std::array<Int, 2>> lastPositions;

    std::vector<std::int32_t> lastVariableValues;

    std::vector<std::string> lastTriggerStates;

    std::int64_t rows = 0;
};

extern ReplayTrace* TheReplayTrace;
