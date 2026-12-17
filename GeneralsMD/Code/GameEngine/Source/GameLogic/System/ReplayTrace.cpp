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

// END @feature fnc12 03/12/2026 TheReplayTrace: -replayTrace <file> (see ReplayTrace.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#define DEFINE_DEATH_NAMES

#include "GameLogic/ReplayTrace.h"

#include "Common/GlobalData.h"
#include "Common/KindOf.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Recorder.h"
#include "Common/Science.h"
#include "Common/SpecialPower.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "Common/version.h"
#include "Common/GameState.h"
#include "GameLogic/Damage.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/TerrainLogic.h"
#include "GameNetwork/GameInfo.h"

#include "end_triggers/process.h"
#include "end_triggers/program.h"

#include <algorithm>
#include <climits>
#include <cstdio>

namespace {
    ReplayTrace theReplayTrace;

    // The trace database's format (the tables of Core/Libraries/Source/ReplayTraceStore).
    constexpr std::string_view formatVersion = "1";

    // GameDifficulty in the engine's order (GameCommon.h).
    constexpr std::array<std::string_view, DIFFICULTY_COUNT> difficultyNames = {"EASY", "NORMAL", "HARD"};

    // Rows are committed once every this many logic frames.
    constexpr UnsignedInt commitFrames = 300;

    std::string integerText(std::int64_t value) {
        return std::to_string(value);
    }
}

ReplayTrace* TheReplayTrace = &theReplayTrace;

ReplayTrace::~ReplayTrace() {
    // The game did not end the replay (it quit): what was written is kept.
    this->traceWriter.close();
}

std::int64_t ReplayTrace::nextSequence() {
    ++this->rows;
    return ++this->sequence;
}

std::int64_t ReplayTrace::currentFrame() const {
    return static_cast<std::int64_t>(TheGameLogic->getFrame());
}

void ReplayTrace::addMeta(std::string_view key, std::string_view value) {
    replay_trace::MetaRow metaRow;
    metaRow.key = key;
    metaRow.value = value;
    this->traceWriter.add(metaRow);
}

void ReplayTrace::start() {
    finish();
    this->replayTraceOptions = TheGlobalData->m_replayTraceOptions;
    if (this->replayTraceOptions.file.isEmpty()) {
        return;
    }
    const std::string problem = this->traceWriter.open(this->replayTraceOptions.file.str());
    if (!problem.empty()) {
        fprintf(stderr,
                "[ReplayTrace] ERROR cannot write '%s': %s\n",
                this->replayTraceOptions.file.str(),
                problem.c_str());
        fflush(stderr);
        return;
    }
    this->on = true;
    this->sequence = 0;
    this->rows = 0;
    this->objectStates.clear();
    this->pendingObjects.clear();
    this->createdFrames.clear();
    this->pendingUpgrades.clear();
    this->describedTemplates.clear();
    this->areas.clear();
    this->incomes.fill(0);
    this->spendings.fill(0);
    // The first money rows give every player's starting cash.
    this->lastMoney.fill(UINT_MAX);
    this->lastPositions.clear();
    this->lastVariableValues.clear();
    this->lastTriggerStates.clear();

    addMeta("format_version", formatVersion);
    addMeta("engine_commit", TheVersion != nullptr ? TheVersion->getAsciiGitShortHash().str() : "");
    // Names, not paths: a trace says nothing of the folders of the machine that made it.
    const std::string replayPath = TheRecorder->getCurrentReplayFilename().str();
    addMeta("replay", replayPath.substr(replayPath.find_last_of("/\\") + 1));
    // END @feature fnc12 04/12/2026 A game loaded from a save plays the map extracted to the save folder:
    // the trace names the map the save was made on.
    const Bool loadedMap = TheGameState != nullptr && TheGameState->isInSaveDirectory(TheGlobalData->m_mapName);
    std::string mapPath = loadedMap ? TheGameState->getPristineMapName().str() : TheGlobalData->m_mapName.str();
    std::replace(mapPath.begin(), mapPath.end(), '\\', '/');
    const std::size_t mapsFolder = mapPath.rfind("Maps/");
    addMeta("map", mapsFolder == std::string::npos ? mapPath : mapPath.substr(mapsFolder + 5));
    addMeta("frames_per_second", integerText(LOGICFRAMES_PER_SECOND));
    addMeta("replay_frames", integerText(TheRecorder->getPlaybackFrameCount()));
    addMeta("money_frames", integerText(this->replayTraceOptions.moneyFrames));
    addMeta("position_frames", integerText(this->replayTraceOptions.positionFrames));
    addMeta("all_objects", this->replayTraceOptions.allObjects ? "1" : "0");
    writeMap();
    writeTerrain();
    writePlayers();
    this->traceWriter.commit();
}

void ReplayTrace::gameLoaded() {
    if (!isOn()) {
        return;
    }
    addMeta("start_frame", integerText(currentFrame()));
    for (const Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        objectCreated(*object);
    }
    this->traceWriter.commit();
}

void ReplayTrace::finish() {
    if (!isOn()) {
        return;
    }
    addMeta("end_frame", integerText(currentFrame()));
    this->traceWriter.close();
    this->on = false;
    fprintf(stderr,
            "[ReplayTrace] wrote %lld event rows to '%s'\n",
            static_cast<long long>(this->rows),
            this->replayTraceOptions.file.str());
    fflush(stderr);
}

void ReplayTrace::writeMap() {
    if (TheTerrainLogic != nullptr) {
        Region3D extent;
        TheTerrainLogic->getExtent(&extent);
        addMeta("extent",
                integerText(static_cast<Int>(extent.lo.x)) + "," + integerText(static_cast<Int>(extent.lo.y)) + " " +
                    integerText(static_cast<Int>(extent.hi.x)) + "," + integerText(static_cast<Int>(extent.hi.y)));
    }
    for (const PolygonTrigger* polygonTrigger = PolygonTrigger::getFirstPolygonTrigger(); polygonTrigger != nullptr;
         polygonTrigger = polygonTrigger->getNext()) {
        if (polygonTrigger->isWaterArea()) {
            continue;
        }
        this->areas.push_back(polygonTrigger);
        replay_trace::AreaRow areaRow;
        areaRow.areaID = static_cast<std::int64_t>(this->areas.size());
        areaRow.name = polygonTrigger->getTriggerName().str();
        this->traceWriter.add(areaRow);
        for (Int pointIndex = 0; pointIndex < polygonTrigger->getNumPoints(); ++pointIndex) {
            const ICoord3D& point = *polygonTrigger->getPoint(pointIndex);
            replay_trace::AreaPointRow areaPointRow;
            areaPointRow.areaID = areaRow.areaID;
            areaPointRow.pointIndex = pointIndex;
            areaPointRow.x = point.x;
            areaPointRow.y = point.y;
            this->traceWriter.add(areaPointRow);
        }
    }
}

void ReplayTrace::writeTerrain() {
    const Int cellSize = this->replayTraceOptions.terrainCellSize;
    if (cellSize <= 0 || TheTerrainLogic == nullptr) {
        return;
    }
    addMeta("terrain_cell_size", integerText(cellSize));
    Region3D extent;
    TheTerrainLogic->getExtent(&extent);
    const Int columns = static_cast<Int>((extent.hi.x - extent.lo.x) / cellSize);
    const Int rows = static_cast<Int>((extent.hi.y - extent.lo.y) / cellSize);
    for (Int row = 0; row < rows; ++row) {
        const Real y = extent.lo.y + (row + 0.5f) * cellSize;
        for (Int column = 0; column < columns; ++column) {
            const Real x = extent.lo.x + (column + 0.5f) * cellSize;
            replay_trace::TerrainCellRow terrainCellRow;
            terrainCellRow.gridRow = row;
            terrainCellRow.gridColumn = column;
            terrainCellRow.x = static_cast<Int>(x);
            terrainCellRow.y = static_cast<Int>(y);
            terrainCellRow.height = static_cast<Int>(TheTerrainLogic->getGroundHeight(x, y));
            terrainCellRow.water = TheTerrainLogic->isUnderwater(x, y) ? true : false;
            this->traceWriter.add(terrainCellRow);
        }
    }
}

void ReplayTrace::writePlayers() {
    const Int localSlot = TheGameInfo != nullptr ? TheGameInfo->getLocalSlotNum() : -1;
    for (Int playerIndex = 0; playerIndex < ThePlayerList->getPlayerCount(); ++playerIndex) {
        Player* player = ThePlayerList->getNthPlayer(playerIndex);
        if (player == nullptr) {
            continue;
        }
        replay_trace::PlayerRow playerRow;
        playerRow.playerIndex = playerIndex;
        AsciiString name;
        name.translate(player->getPlayerDisplayName());
        playerRow.name = name.str();
        playerRow.side = player->getSide().str();
        playerRow.playerTemplate =
            player->getPlayerTemplate() != nullptr ? player->getPlayerTemplate()->getName().str() : "";
        playerRow.human = player->getPlayerType() == PLAYER_HUMAN;
        if (!playerRow.human) {
            const Int difficulty = static_cast<Int>(player->getPlayerDifficulty());
            if (difficulty >= 0 && difficulty < DIFFICULTY_COUNT) {
                playerRow.difficulty = std::string(difficultyNames.at(static_cast<std::size_t>(difficulty)));
            }
        }
        const Int slotIndex = ThePlayerList->getSlotIndex(playerIndex);
        const GameSlot* gameSlot =
            (TheGameInfo != nullptr && slotIndex >= 0) ? TheGameInfo->getConstSlot(slotIndex) : nullptr;
        if (gameSlot != nullptr) {
            playerRow.slot = slotIndex;
            playerRow.team = gameSlot->getTeamNumber();
            playerRow.startPosition = gameSlot->getStartPos();
            playerRow.color = gameSlot->getColor();
            playerRow.local = slotIndex == localSlot;
            playerRow.observer = gameSlot->getPlayerTemplate() == PLAYERTEMPLATE_OBSERVER;
        }
        this->traceWriter.add(playerRow);
    }
}

ReplayTraceObjectState& ReplayTrace::stateOf(ObjectID objectID) {
    const std::size_t index = static_cast<std::size_t>(objectID);
    if (index >= this->objectStates.size()) {
        this->objectStates.resize(index + 1024, ReplayTraceObjectState::unknown);
    }
    return this->objectStates.at(index);
}

bool ReplayTrace::isSkipped(const Object& object) const {
    return !this->replayTraceOptions.allObjects && object.isKindOf(KINDOF_PROJECTILE);
}

void ReplayTrace::objectCreated(const Object& object) {
    ReplayTraceObjectState& state = stateOf(object.getID());
    if (isSkipped(object)) {
        state = ReplayTraceObjectState::skipped;
        return;
    }
    state = ReplayTraceObjectState::pending;
    this->pendingObjects.push_back(object.getID());
    const std::size_t index = static_cast<std::size_t>(object.getID());
    if (index >= this->createdFrames.size()) {
        this->createdFrames.resize(index + 1024, 0);
    }
    this->createdFrames.at(index) = TheGameLogic->getFrame();
}

void ReplayTrace::describeTemplate(const ThingTemplate& thingTemplate) {
    const std::size_t templateIndex = thingTemplate.getTemplateID();
    if (templateIndex >= this->describedTemplates.size()) {
        this->describedTemplates.resize(templateIndex + 256, false);
    }
    if (this->describedTemplates.at(templateIndex)) {
        return;
    }
    this->describedTemplates.at(templateIndex) = true;
    replay_trace::ObjectTypeRow objectTypeRow;
    objectTypeRow.typeID = static_cast<std::int64_t>(templateIndex);
    objectTypeRow.name = thingTemplate.getName().str();
    objectTypeRow.buildCost = thingTemplate.friend_getBuildCost();
    this->traceWriter.add(objectTypeRow);
    for (Int kindOf = 0; kindOf < KINDOF_COUNT; ++kindOf) {
        if (!thingTemplate.isKindOf(static_cast<KindOfType>(kindOf))) {
            continue;
        }
        replay_trace::ObjectTypeKindOfRow objectTypeKindOfRow;
        objectTypeKindOfRow.typeID = objectTypeRow.typeID;
        objectTypeKindOfRow.kindOf = KindOfMaskType::getNameFromSingleBit(kindOf);
        this->traceWriter.add(objectTypeKindOfRow);
    }
}

void ReplayTrace::introduce(const Object& object) {
    stateOf(object.getID()) = ReplayTraceObjectState::introduced;
    describeTemplate(*object.getTemplate());
    replay_trace::ObjectRow objectRow;
    objectRow.objectID = static_cast<std::int64_t>(object.getID());
    objectRow.typeID = object.getTemplate()->getTemplateID();
    objectRow.playerIndex = playerIndexOf(object.getControllingPlayer());
    // An object inside another (a soldier made in a Troop Crawler) has no world position of its own yet.
    const Object* container = object.getContainedBy();
    const Coord3D& position = container != nullptr ? *container->getPosition() : *object.getPosition();
    objectRow.x = static_cast<Int>(position.x);
    objectRow.y = static_cast<Int>(position.y);
    if (container != nullptr) {
        objectRow.containerID = nameObject(*container);
    }
    const ObjectID producerID = object.getProducerID();
    if (producerID != INVALID_ID && producerID != object.getID()) {
        objectRow.producerID = nameObjectID(producerID);
    }
    objectRow.underConstruction = object.testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) ? true : false;
    const std::size_t index = static_cast<std::size_t>(object.getID());
    objectRow.frame = index < this->createdFrames.size() ? this->createdFrames.at(index) : currentFrame();
    objectRow.sequence = nextSequence();
    this->traceWriter.add(objectRow);
    for (auto iterator = this->pendingUpgrades.begin(); iterator != this->pendingUpgrades.end();) {
        if (iterator->objectID != object.getID()) {
            ++iterator;
            continue;
        }
        replay_trace::UpgradeRow upgradeRow;
        upgradeRow.objectID = objectRow.objectID;
        upgradeRow.upgrade = iterator->upgrade;
        upgradeRow.frame = iterator->frame;
        upgradeRow.sequence = nextSequence();
        this->traceWriter.add(upgradeRow);
        iterator = this->pendingUpgrades.erase(iterator);
    }
    if (this->replayTraceOptions.positionFrames > 0) {
        if (index >= this->lastPositions.size()) {
            this->lastPositions.resize(index + 1024, {INT_MIN, INT_MIN});
        }
        this->lastPositions.at(index) = {static_cast<Int>(objectRow.x), static_cast<Int>(objectRow.y)};
    }
}

std::optional<std::int64_t> ReplayTrace::nameObject(const Object& object) {
    const Object* named = &object;
    if (stateOf(object.getID()) == ReplayTraceObjectState::skipped) {
        // A projectile is named by its launcher, when that is still in the world.
        const Object* producer = TheGameLogic->findObjectByID(object.getProducerID());
        if (producer == nullptr || stateOf(producer->getID()) == ReplayTraceObjectState::skipped) {
            return std::nullopt;
        }
        named = producer;
    }
    const ReplayTraceObjectState state = stateOf(named->getID());
    if (state == ReplayTraceObjectState::pending || state == ReplayTraceObjectState::unknown) {
        introduce(*named);
    }
    return static_cast<std::int64_t>(named->getID());
}

std::optional<std::int64_t> ReplayTrace::nameObjectID(ObjectID objectID) {
    if (objectID == INVALID_ID) {
        return std::nullopt;
    }
    const Object* object = TheGameLogic->findObjectByID(objectID);
    if (object != nullptr) {
        return nameObject(*object);
    }
    // Gone already: named by its id (an earlier row has it, unless it was left out).
    return static_cast<std::int64_t>(objectID);
}

std::optional<std::int64_t> ReplayTrace::playerIndexOf(const Player* player) const {
    if (player == nullptr) {
        return std::nullopt;
    }
    return player->getPlayerIndex();
}

void ReplayTrace::objectDamaged(const Object& object,
                                const DamageInfo& damageInfo,
                                Real armorAdjustedAmount,
                                Real healthAfter) {
    const ReplayTraceObjectState state = stateOf(object.getID());
    if (state == ReplayTraceObjectState::skipped || state == ReplayTraceObjectState::dead) {
        return;
    }
    replay_trace::DamageRow damageRow;
    damageRow.objectID = nameObject(object).value_or(static_cast<std::int64_t>(object.getID()));
    const ObjectID sourceID = damageInfo.in.m_sourceID;
    const Object* attacker = sourceID != INVALID_ID ? TheGameLogic->findObjectByID(sourceID) : nullptr;
    if (attacker != nullptr) {
        damageRow.attackerObjectID = nameObject(*attacker);
        damageRow.attackerPlayerIndex = playerIndexOf(attacker->getControllingPlayer());
    } else if (damageInfo.in.m_sourcePlayerMask != 0) {
        damageRow.attackerPlayerIndex =
            playerIndexOf(ThePlayerList->getPlayerFromMask(damageInfo.in.m_sourcePlayerMask));
    }
    const Int damageType = static_cast<Int>(damageInfo.in.m_damageType);
    if (damageType >= 0 && damageType < DAMAGE_NUM_TYPES) {
        damageRow.damageType = DamageTypeFlags::getNameFromSingleBit(damageType);
    }
    damageRow.amount = damageInfo.in.m_amount;
    damageRow.armorAdjustedAmount = armorAdjustedAmount;
    damageRow.dealtAmount = damageInfo.out.m_actualDamageClipped;
    damageRow.healthAfter = healthAfter;
    damageRow.frame = currentFrame();
    damageRow.sequence = nextSequence();
    this->traceWriter.add(damageRow);
}

void ReplayTrace::objectDied(const Object& object, const DamageInfo& damageInfo) {
    const ReplayTraceObjectState state = stateOf(object.getID());
    if (state == ReplayTraceObjectState::skipped || state == ReplayTraceObjectState::dead) {
        return;
    }
    replay_trace::DeathRow deathRow;
    deathRow.objectID = nameObject(object).value_or(static_cast<std::int64_t>(object.getID()));
    deathRow.playerIndex = playerIndexOf(object.getControllingPlayer());
    const ObjectID sourceID = damageInfo.in.m_sourceID;
    const Object* killer = sourceID != INVALID_ID ? TheGameLogic->findObjectByID(sourceID) : nullptr;
    if (killer != nullptr) {
        deathRow.killerObjectID = nameObject(*killer);
        deathRow.killerPlayerIndex = playerIndexOf(killer->getControllingPlayer());
    } else if (damageInfo.in.m_sourcePlayerMask != 0) {
        deathRow.killerPlayerIndex = playerIndexOf(ThePlayerList->getPlayerFromMask(damageInfo.in.m_sourcePlayerMask));
    }
    const Coord3D& position = *object.getPosition();
    deathRow.x = static_cast<Int>(position.x);
    deathRow.y = static_cast<Int>(position.y);
    const Int deathType = static_cast<Int>(damageInfo.in.m_deathType);
    if (deathType >= 0 && deathType < DEATH_NUM_TYPES) {
        deathRow.deathType = TheDeathNames[deathType];
    }
    deathRow.frame = currentFrame();
    deathRow.sequence = nextSequence();
    this->traceWriter.add(deathRow);

    // The integer point of the END triggers' area.contains (EndTriggerFunctions::areaContains).
    ICoord3D point;
    point.x = static_cast<Int>(position.x);
    point.y = static_cast<Int>(position.y);
    point.z = static_cast<Int>(position.z);
    for (std::size_t areaIndex = 0; areaIndex < this->areas.size(); ++areaIndex) {
        if (!this->areas.at(areaIndex)->pointInTrigger(point)) {
            continue;
        }
        replay_trace::DeathAreaRow deathAreaRow;
        deathAreaRow.objectID = deathRow.objectID;
        deathAreaRow.areaID = static_cast<std::int64_t>(areaIndex + 1);
        this->traceWriter.add(deathAreaRow);
    }
    stateOf(object.getID()) = ReplayTraceObjectState::dead;
}

void ReplayTrace::objectDestroyed(const Object& object) {
    ReplayTraceObjectState& state = stateOf(object.getID());
    if (state == ReplayTraceObjectState::pending) {
        // Came and went before it was placed or named: left out (with the upgrades it got).
        state = ReplayTraceObjectState::skipped;
        std::erase_if(this->pendingUpgrades, [&object](const ReplayTracePendingUpgrade& pendingUpgrade) {
            return pendingUpgrade.objectID == object.getID();
        });
        return;
    }
    if (state != ReplayTraceObjectState::introduced) {
        return;
    }
    state = ReplayTraceObjectState::dead;
    replay_trace::RemovalRow removalRow;
    removalRow.objectID = static_cast<std::int64_t>(object.getID());
    removalRow.frame = currentFrame();
    removalRow.sequence = nextSequence();
    this->traceWriter.add(removalRow);
}

void ReplayTrace::objectTeamChanged(const Object& object, const Player* oldPlayer) {
    if (stateOf(object.getID()) != ReplayTraceObjectState::introduced) {
        return;
    }
    const Player* newPlayer = object.getControllingPlayer();
    if (newPlayer == oldPlayer) {
        return;
    }
    replay_trace::OwnerChangeRow ownerChangeRow;
    ownerChangeRow.objectID = static_cast<std::int64_t>(object.getID());
    ownerChangeRow.oldPlayerIndex = playerIndexOf(oldPlayer);
    ownerChangeRow.newPlayerIndex = playerIndexOf(newPlayer);
    ownerChangeRow.frame = currentFrame();
    ownerChangeRow.sequence = nextSequence();
    this->traceWriter.add(ownerChangeRow);
}

void ReplayTrace::constructionCompleted(const Object& structure) {
    const std::optional<std::int64_t> objectID = nameObject(structure);
    if (!objectID) {
        return;
    }
    replay_trace::ConstructionRow constructionRow;
    constructionRow.objectID = *objectID;
    constructionRow.frame = currentFrame();
    constructionRow.sequence = nextSequence();
    this->traceWriter.add(constructionRow);
}

void ReplayTrace::playerUpgradeCompleted(const Player& player, const UpgradeTemplate& upgradeTemplate) {
    replay_trace::UpgradeRow upgradeRow;
    upgradeRow.playerIndex = player.getPlayerIndex();
    upgradeRow.upgrade = upgradeTemplate.getUpgradeName().str();
    upgradeRow.frame = currentFrame();
    upgradeRow.sequence = nextSequence();
    this->traceWriter.add(upgradeRow);
}

void ReplayTrace::objectUpgradeGiven(const Object& object, const UpgradeTemplate& upgradeTemplate) {
    const ReplayTraceObjectState state = stateOf(object.getID());
    if (state == ReplayTraceObjectState::skipped) {
        return;
    }
    if (state == ReplayTraceObjectState::pending) {
        // Not placed yet (a unit as its factory makes it): written after its row.
        this->pendingUpgrades.push_back(
            {object.getID(), TheGameLogic->getFrame(), upgradeTemplate.getUpgradeName().str()});
        return;
    }
    replay_trace::UpgradeRow upgradeRow;
    upgradeRow.objectID = nameObject(object);
    upgradeRow.upgrade = upgradeTemplate.getUpgradeName().str();
    upgradeRow.frame = currentFrame();
    upgradeRow.sequence = nextSequence();
    this->traceWriter.add(upgradeRow);
}

void ReplayTrace::scienceAdded(const Player& player, ScienceType science) {
    replay_trace::ScienceRow scienceRow;
    scienceRow.playerIndex = player.getPlayerIndex();
    scienceRow.science = TheScienceStore->getInternalNameForScience(science).str();
    scienceRow.frame = currentFrame();
    scienceRow.sequence = nextSequence();
    this->traceWriter.add(scienceRow);
}

void ReplayTrace::rankChanged(const Player& player, Int rankLevel) {
    replay_trace::RankRow rankRow;
    rankRow.playerIndex = player.getPlayerIndex();
    rankRow.rankLevel = rankLevel;
    rankRow.frame = currentFrame();
    rankRow.sequence = nextSequence();
    this->traceWriter.add(rankRow);
}

void ReplayTrace::specialPowerTriggered(const Object& object,
                                        const SpecialPowerTemplate& specialPowerTemplate,
                                        const Coord3D* location) {
    replay_trace::SpecialPowerRow specialPowerRow;
    specialPowerRow.objectID = nameObject(object).value_or(static_cast<std::int64_t>(object.getID()));
    specialPowerRow.specialPower = specialPowerTemplate.getName().str();
    if (location != nullptr) {
        specialPowerRow.x = static_cast<Int>(location->x);
        specialPowerRow.y = static_cast<Int>(location->y);
    }
    specialPowerRow.frame = currentFrame();
    specialPowerRow.sequence = nextSequence();
    this->traceWriter.add(specialPowerRow);
}

void ReplayTrace::moneyDeposited(Int playerIndex, UnsignedInt amount) {
    if (playerIndex >= 0 && playerIndex < MAX_PLAYER_COUNT) {
        this->incomes.at(static_cast<std::size_t>(playerIndex)) += static_cast<Int>(amount);
    }
}

void ReplayTrace::moneyWithdrawn(Int playerIndex, UnsignedInt amount) {
    if (playerIndex >= 0 && playerIndex < MAX_PLAYER_COUNT) {
        this->spendings.at(static_cast<std::size_t>(playerIndex)) += static_cast<Int>(amount);
    }
}

void ReplayTrace::writeMoney(UnsignedInt frame) {
    for (Int playerIndex = 0; playerIndex < ThePlayerList->getPlayerCount() && playerIndex < MAX_PLAYER_COUNT;
         ++playerIndex) {
        const Player* player = ThePlayerList->getNthPlayer(playerIndex);
        if (player == nullptr) {
            continue;
        }
        const std::size_t index = static_cast<std::size_t>(playerIndex);
        const UnsignedInt cash = player->getMoney()->countMoney();
        if (cash == this->lastMoney.at(index) && this->incomes.at(index) == 0 && this->spendings.at(index) == 0) {
            continue;
        }
        replay_trace::MoneyRow moneyRow;
        moneyRow.playerIndex = playerIndex;
        moneyRow.cash = cash;
        moneyRow.deposited = this->incomes.at(index);
        moneyRow.withdrawn = this->spendings.at(index);
        moneyRow.frame = frame;
        moneyRow.sequence = nextSequence();
        this->traceWriter.add(moneyRow);
        this->lastMoney.at(index) = cash;
        this->incomes.at(index) = 0;
        this->spendings.at(index) = 0;
    }
}

void ReplayTrace::writePositions(UnsignedInt frame) {
    for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        if (stateOf(object->getID()) != ReplayTraceObjectState::introduced) {
            continue;
        }
        const std::size_t index = static_cast<std::size_t>(object->getID());
        if (index >= this->lastPositions.size()) {
            this->lastPositions.resize(index + 1024, {INT_MIN, INT_MIN});
        }
        const std::array<Int, 2> position = {static_cast<Int>(object->getPosition()->x),
                                             static_cast<Int>(object->getPosition()->y)};
        if (position == this->lastPositions.at(index)) {
            continue;
        }
        this->lastPositions.at(index) = position;
        replay_trace::PositionRow positionRow;
        positionRow.frame = frame;
        positionRow.objectID = static_cast<std::int64_t>(object->getID());
        positionRow.x = position.at(0);
        positionRow.y = position.at(1);
        this->traceWriter.add(positionRow);
        ++this->rows;
    }
    writeMovements(frame);
}

// END @feature fnc12 17/12/2026 Where each unit on its way somewhere is going, its AI state and how long it is
// blocked (the table "movements"): positions alone do not show a unit that stands still with a move order (the owner's
// Bay of Pigs playtest of 17/12/2026: boats and infantry pressed against the shore). Read only: const getters.
void ReplayTrace::writeMovements(UnsignedInt frame) {
    for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        if (stateOf(object->getID()) != ReplayTraceObjectState::introduced) {
            continue;
        }
        const AIUpdateInterface* aiUpdateInterface = object->getAI();
        if (aiUpdateInterface == nullptr || object->isKindOf(KINDOF_STRUCTURE)) {
            continue;
        }
        const Bool moving = aiUpdateInterface->isMoving();
        const Int blockedFrames = aiUpdateInterface->getNumFramesBlocked();
        const Bool stuck = aiUpdateInterface->isBlockedAndStuck();
        if (!moving && blockedFrames == 0 && !stuck) {
            continue;
        }
        replay_trace::MovementRow movementRow;
        movementRow.frame = frame;
        movementRow.objectID = static_cast<std::int64_t>(object->getID());
        movementRow.x = static_cast<std::int64_t>(object->getPosition()->x);
        movementRow.y = static_cast<std::int64_t>(object->getPosition()->y);
        const Coord3D* goalCoord3D = aiUpdateInterface->getGoalPosition();
        if (goalCoord3D != nullptr) {
            movementRow.goalX = static_cast<std::int64_t>(goalCoord3D->x);
            movementRow.goalY = static_cast<std::int64_t>(goalCoord3D->y);
        }
        // Path has no const getter of its last node; reading it changes nothing.
        Path* path = const_cast<Path*>(aiUpdateInterface->getPath());
        const PathNode* lastPathNode = path != nullptr ? path->getLastNode() : nullptr;
        if (lastPathNode != nullptr) {
            movementRow.pathEndX = static_cast<std::int64_t>(lastPathNode->getPosition()->x);
            movementRow.pathEndY = static_cast<std::int64_t>(lastPathNode->getPosition()->y);
        }
        if (const Object* victimObject = aiUpdateInterface->getCurrentVictim()) {
            movementRow.victimID = static_cast<std::int64_t>(victimObject->getID());
        }
        movementRow.aiState = std::to_string(static_cast<Int>(aiUpdateInterface->getAIStateType()));
        movementRow.moving = moving ? 1 : 0;
        movementRow.blockedFrames = blockedFrames;
        movementRow.stuck = stuck ? 1 : 0;
        this->traceWriter.add(movementRow);
        ++this->rows;
    }
}

void ReplayTrace::frameEnded(UnsignedInt frame) {
    // A unit a factory makes is placed at its door a few frames after it is created: until it has a
    // position (or a container) and nobody named it, its row waits (for a second at most).
    std::vector<ObjectID> waiting;
    for (const ObjectID objectID: this->pendingObjects) {
        if (stateOf(objectID) != ReplayTraceObjectState::pending) {
            continue;
        }
        const Object* object = TheGameLogic->findObjectByID(objectID);
        if (object == nullptr) {
            continue;
        }
        const Coord3D& position = *object->getPosition();
        const bool unplaced = position.x == 0.0f && position.y == 0.0f && object->getContainedBy() == nullptr;
        const UnsignedInt createdFrame = this->createdFrames.at(static_cast<std::size_t>(objectID));
        if (unplaced && frame < createdFrame + LOGICFRAMES_PER_SECOND) {
            waiting.push_back(objectID);
        } else {
            introduce(*object);
        }
    }
    this->pendingObjects.swap(waiting);
    if (this->replayTraceOptions.moneyFrames > 0 && frame % this->replayTraceOptions.moneyFrames == 0) {
        writeMoney(frame);
    }
    if (this->replayTraceOptions.positionFrames > 0 && frame > 0 &&
        frame % this->replayTraceOptions.positionFrames == 0) {
        writePositions(frame);
    }
    if (frame % commitFrames == 0) {
        this->traceWriter.commit();
    }
}

std::string ReplayTrace::describeArgument(const GameMessage& gameMessage,
                                          Int argumentIndex,
                                          replay_trace::CommandArgumentRow& commandArgumentRow) {
    // The integer argument that names something (GameLogicDispatch.cpp reads them so).
    const GameMessage::Type type = gameMessage.getType();
    const bool namesTemplate =
        argumentIndex == 0 && (type == GameMessage::MSG_QUEUE_UNIT_CREATE || type == GameMessage::MSG_DOZER_CONSTRUCT ||
                               type == GameMessage::MSG_DOZER_CONSTRUCT_LINE);
    const bool namesUpgrade = (argumentIndex == 1 && type == GameMessage::MSG_QUEUE_UPGRADE) ||
                              (argumentIndex == 0 && type == GameMessage::MSG_CANCEL_UPGRADE);
    const bool namesScience = argumentIndex == 0 && type == GameMessage::MSG_PURCHASE_SCIENCE;
    const bool namesSpecialPower = argumentIndex == 0 && (type == GameMessage::MSG_DO_SPECIAL_POWER ||
                                                          type == GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION ||
                                                          type == GameMessage::MSG_DO_SPECIAL_POWER_AT_OBJECT);

    const GameMessageArgumentType& argument = *gameMessage.getArgument(argumentIndex);
    switch (gameMessage.getArgumentDataType(argumentIndex)) {
        case ARGUMENTDATATYPE_INTEGER: {
            commandArgumentRow.dataType = "INTEGER";
            commandArgumentRow.integerValue = argument.integer;
            std::string name;
            if (namesTemplate) {
                const ThingTemplate* thingTemplate =
                    TheThingFactory->findByTemplateID(static_cast<UnsignedShort>(argument.integer));
                if (thingTemplate != nullptr) {
                    name = thingTemplate->getName().str();
                }
            } else if (namesUpgrade) {
                const UpgradeTemplate* upgradeTemplate =
                    TheUpgradeCenter->findUpgradeByKey(static_cast<NameKeyType>(argument.integer));
                if (upgradeTemplate != nullptr) {
                    name = upgradeTemplate->getUpgradeName().str();
                }
            } else if (namesScience) {
                name = TheScienceStore->getInternalNameForScience(static_cast<ScienceType>(argument.integer)).str();
            } else if (namesSpecialPower) {
                const SpecialPowerTemplate* specialPowerTemplate =
                    TheSpecialPowerStore->findSpecialPowerTemplateByID(static_cast<UnsignedInt>(argument.integer));
                if (specialPowerTemplate != nullptr) {
                    name = specialPowerTemplate->getName().str();
                }
            }
            if (name.empty()) {
                return integerText(argument.integer);
            }
            commandArgumentRow.name = name;
            return name;
        }
        case ARGUMENTDATATYPE_REAL: {
            commandArgumentRow.dataType = "REAL";
            commandArgumentRow.realValue = static_cast<double>(argument.real);
            std::array<char, 32> number{};
            std::snprintf(number.data(), number.size(), "%.2f", static_cast<double>(argument.real));
            return number.data();
        }
        case ARGUMENTDATATYPE_BOOLEAN:
            commandArgumentRow.dataType = "BOOLEAN";
            commandArgumentRow.integerValue = argument.boolean ? 1 : 0;
            return argument.boolean ? "1" : "0";
        case ARGUMENTDATATYPE_OBJECTID: {
            commandArgumentRow.dataType = "OBJECTID";
            commandArgumentRow.objectID = nameObjectID(argument.objectID);
            if (!commandArgumentRow.objectID) {
                return "-";
            }
            return "#" + integerText(*commandArgumentRow.objectID);
        }
        case ARGUMENTDATATYPE_DRAWABLEID:
            commandArgumentRow.dataType = "DRAWABLEID";
            commandArgumentRow.integerValue = static_cast<Int>(argument.drawableID);
            return "drawable" + integerText(static_cast<Int>(argument.drawableID));
        case ARGUMENTDATATYPE_TEAMID:
            commandArgumentRow.dataType = "TEAMID";
            commandArgumentRow.integerValue = argument.teamID;
            return "team" + integerText(argument.teamID);
        case ARGUMENTDATATYPE_LOCATION:
            commandArgumentRow.dataType = "LOCATION";
            commandArgumentRow.x = static_cast<Int>(argument.location.x);
            commandArgumentRow.y = static_cast<Int>(argument.location.y);
            return "@" + integerText(*commandArgumentRow.x) + "," + integerText(*commandArgumentRow.y);
        case ARGUMENTDATATYPE_PIXEL:
            commandArgumentRow.dataType = "PIXEL";
            commandArgumentRow.x = argument.pixel.x;
            commandArgumentRow.y = argument.pixel.y;
            return "pixel" + integerText(argument.pixel.x) + "," + integerText(argument.pixel.y);
        case ARGUMENTDATATYPE_PIXELREGION:
            commandArgumentRow.dataType = "PIXELREGION";
            commandArgumentRow.x = argument.pixelRegion.lo.x;
            commandArgumentRow.y = argument.pixelRegion.lo.y;
            return "pixels" + integerText(argument.pixelRegion.lo.x) + "," + integerText(argument.pixelRegion.lo.y) +
                   "," + integerText(argument.pixelRegion.hi.x) + "," + integerText(argument.pixelRegion.hi.y);
        case ARGUMENTDATATYPE_TIMESTAMP:
            commandArgumentRow.dataType = "TIMESTAMP";
            commandArgumentRow.integerValue = argument.timestamp;
            return "time" + integerText(argument.timestamp);
        default:
            commandArgumentRow.dataType = "UNKNOWN";
            return "?";
    }
}

void ReplayTrace::command(const GameMessage& gameMessage) {
    const GameMessage::Type type = gameMessage.getType();
    if (type <= GameMessage::MSG_BEGIN_NETWORK_MESSAGES || type >= GameMessage::MSG_END_NETWORK_MESSAGES) {
        return;
    }
    if (type == GameMessage::MSG_LOGIC_CRC || type == GameMessage::MSG_SET_REPLAY_CAMERA) {
        return;
    }

    replay_trace::CommandRow commandRow;
    commandRow.playerIndex = gameMessage.getPlayerIndex();
    std::string_view commandName = gameMessage.getCommandAsString();
    if (commandName.substr(0, 4) == "MSG_") {
        commandName.remove_prefix(4);
    }
    commandRow.commandType = commandName;
    std::vector<replay_trace::CommandArgumentRow> commandArgumentRows;
    UnicodeString wideText;
    for (Int argumentIndex = 0; argumentIndex < gameMessage.getArgumentCount(); ++argumentIndex) {
        if (gameMessage.getArgumentDataType(argumentIndex) == ARGUMENTDATATYPE_WIDECHAR) {
            // A beacon's text: one character per argument, kept as one text.
            wideText.concat(gameMessage.getArgument(argumentIndex)->wChar);
            continue;
        }
        replay_trace::CommandArgumentRow commandArgumentRow;
        commandArgumentRow.argumentIndex = argumentIndex;
        const std::string text = describeArgument(gameMessage, argumentIndex, commandArgumentRow);
        if (!commandRow.arguments.empty()) {
            commandRow.arguments += ' ';
        }
        commandRow.arguments += text;
        commandArgumentRows.push_back(std::move(commandArgumentRow));
    }
    if (!wideText.isEmpty()) {
        AsciiString asciiText;
        asciiText.translate(wideText);
        replay_trace::CommandArgumentRow commandArgumentRow;
        commandArgumentRow.argumentIndex = gameMessage.getArgumentCount();
        commandArgumentRow.dataType = "WIDECHAR";
        commandArgumentRow.name = asciiText.str();
        if (!commandRow.arguments.empty()) {
            commandRow.arguments += ' ';
        }
        commandRow.arguments += "'" + *commandArgumentRow.name + "'";
        commandArgumentRows.push_back(std::move(commandArgumentRow));
    }
    // The objects it names got their rows above: the command comes after them.
    commandRow.frame = currentFrame();
    commandRow.sequence = nextSequence();
    this->traceWriter.add(commandRow);
    for (replay_trace::CommandArgumentRow& commandArgumentRow: commandArgumentRows) {
        commandArgumentRow.commandSequence = commandRow.sequence;
        this->traceWriter.add(commandArgumentRow);
    }
}

void ReplayTrace::endTriggersRan(const etg::Program& program, const etg::Process& process) {
    const std::size_t variableCount = std::min(program.programVariables.size(), process.variableValues.size());
    const bool firstVariables = this->lastVariableValues.size() != variableCount;
    if (firstVariables) {
        this->lastVariableValues.assign(variableCount, 0);
    }
    for (std::size_t index = 0; index < variableCount; ++index) {
        const std::int32_t value = process.variableValues.at(index);
        if (!firstVariables && value == this->lastVariableValues.at(index)) {
            continue;
        }
        this->lastVariableValues.at(index) = value;
        replay_trace::TriggerVariableRow triggerVariableRow;
        triggerVariableRow.variable = program.programVariables.at(index).name;
        triggerVariableRow.value = value;
        triggerVariableRow.frame = currentFrame();
        triggerVariableRow.sequence = nextSequence();
        this->traceWriter.add(triggerVariableRow);
    }
    const std::size_t triggerCount = std::min(program.programTriggers.size(), process.triggerStates.size());
    if (this->lastTriggerStates.size() != triggerCount) {
        this->lastTriggerStates.assign(triggerCount, std::string());
    }
    for (std::size_t index = 0; index < triggerCount; ++index) {
        const etg::TriggerState& triggerState = process.triggerStates.at(index);
        std::string state = triggerState.on ? "on" : "off";
        if (triggerState.failure) {
            state = "failed";
        }
        if (!program.programTriggers.at(index).enabled) {
            state = "disabled";
        }
        if (state == this->lastTriggerStates.at(index)) {
            continue;
        }
        this->lastTriggerStates.at(index) = state;
        replay_trace::TriggerStateRow triggerStateRow;
        triggerStateRow.triggerName = program.programTriggers.at(index).name;
        triggerStateRow.state = state;
        triggerStateRow.frame = currentFrame();
        triggerStateRow.sequence = nextSequence();
        this->traceWriter.add(triggerStateRow);
    }
}

void ReplayTrace::endTriggerError(std::string_view logLine) {
    replay_trace::TriggerErrorRow triggerErrorRow;
    triggerErrorRow.message = logLine;
    triggerErrorRow.frame = currentFrame();
    triggerErrorRow.sequence = nextSequence();
    this->traceWriter.add(triggerErrorRow);
}

void ReplayTrace::radarEvent(const Object& object, std::string_view radarEventTypeName) {
    replay_trace::RadarEventRow radarEventRow;
    radarEventRow.radarEventType = radarEventTypeName;
    radarEventRow.objectID = nameObject(object).value_or(static_cast<std::int64_t>(object.getID()));
    radarEventRow.x = static_cast<Int>(object.getPosition()->x);
    radarEventRow.y = static_cast<Int>(object.getPosition()->y);
    radarEventRow.frame = currentFrame();
    radarEventRow.sequence = nextSequence();
    this->traceWriter.add(radarEventRow);
}

void ReplayTrace::triggerMessage(std::string_view message) {
    replay_trace::TriggerMessageRow triggerMessageRow;
    triggerMessageRow.text = message;
    triggerMessageRow.frame = currentFrame();
    triggerMessageRow.sequence = nextSequence();
    this->traceWriter.add(triggerMessageRow);
}

void ReplayTrace::crcCompared(UnsignedInt frame, UnsignedInt gameCRC, UnsignedInt replayCRC) {
    replay_trace::CrcRow crcRow;
    crcRow.crcFrame = frame;
    crcRow.crc = gameCRC;
    crcRow.replayCrc = replayCRC;
    crcRow.matchesReplay = gameCRC == replayCRC;
    crcRow.frame = currentFrame();
    crcRow.sequence = nextSequence();
    this->traceWriter.add(crcRow);
}

void ReplayTrace::playerDefeated(const Player& player) {
    replay_trace::GameResultRow gameResultRow;
    gameResultRow.playerIndex = player.getPlayerIndex();
    gameResultRow.result = "defeat";
    gameResultRow.frame = currentFrame();
    gameResultRow.sequence = nextSequence();
    this->traceWriter.add(gameResultRow);
}

void ReplayTrace::playerVictorious(const Player& player) {
    replay_trace::GameResultRow gameResultRow;
    gameResultRow.playerIndex = player.getPlayerIndex();
    gameResultRow.result = "victory";
    gameResultRow.frame = currentFrame();
    gameResultRow.sequence = nextSequence();
    this->traceWriter.add(gameResultRow);
}
