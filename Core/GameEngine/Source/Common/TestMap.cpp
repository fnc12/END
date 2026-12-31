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

// -testMap: start a map straight from the command line (see TestMap.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapImpl.h"
#include "Common/TestMapAgentChannel.h"
#include "Common/TestMapFirstMap.h"

#include "Common/EndMapReport.h"
#include "Common/FrameHitchLog.h"
#include "Common/FrameHitchScope.h"
#include "Common/GameEngine.h"
#include "Common/INIException.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Recorder.h"
#include "Common/Team.h"
#include "Common/ThingTemplate.h"
#include "GameClient/GameClient.h"
#include "GameClient/MapUtil.h"
#include "GameClient/View.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/GameStartSlotRules.h"
#include "GameNetwork/LobbySlotRules.h"
#include "GameNetwork/PlayerTemplateIndexesImpl.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#if RTS_ZEROHOUR
#include "GameLogic/EndTriggers.h"
#endif

#include <algorithm>
#include <chrono>
#include <format>
#include <iostream>
#include <memory>
#include <thread>

TestMapImpl::TestMapImpl(const TestMapSettings& testMapSettings) :
    testMapSettings(testMapSettings),
    testMapAIDifficulties(this->testMapSettings.aiDifficulty, this->testMapListParser),
    testMapGameStarter(this->testMapListParser, this->testMapAIDifficulties),
    testMapSaveLoadCheck(this->testMapSettings.loadFile), testMapRallyPoint(this->testMapSettings.rallyPoint),
    testMapBuildOrders(this->testMapSettings.build, this->testMapListParser, this->testMapCanMakeName),
    testMapCameraOrders(this->testMapSettings.lookAt, this->testMapSettings.cameraAt, this->testMapListParser),
    testMapAttackOrders(this->testMapSettings.attack, this->testMapSettings.attackGround, this->testMapListParser),
    testMapGuardOrders(this->testMapSettings.guard, this->testMapListParser),
    testMapSelectAndMoveOrders(this->testMapSettings.select, this->testMapSettings.move, this->testMapListParser),
    testMapKillOrders(this->testMapSettings.kill, this->testMapListParser),
    testMapPurchaseScienceOrders(this->testMapSettings.purchaseScience, this->testMapListParser),
    testMapFollowKey(this->testMapSettings.follow, this->testMapListParser),
    testMapShotReport(this->testMapSettings.shots, this->testMapListParser),
    testMapProjectileReport(this->testMapSettings.projectiles, this->testMapListParser),
    testMapTrackedObjectReport(this->testMapSettings.listObjects, this->testMapListParser),
    testMapFrameCrcReport(this->testMapSettings.crcLog, this->testMapSettings.crcTraceFrame),
    testMapResultReport(this->testMapPlayerName), testMapDeathLog(this->testMapPlayerName),
    testMapPlayerReport(this->testMapPlayerName), testMapAnimationReport(this->testMapListParser),
    testMapAudioEventReport(this->testMapListParser),
    testMapObjectListReport(this->testMapListParser, this->testMapCanMakeName, this->testMapAnimationReport) {}

void TestMapImpl::noteStartPositionObject(const Team* team) {
    if (team == nullptr) {
        ++this->startObjectsSkipped;
        return;
    }
    ++this->startObjects;
    if (ThePlayerList && team->getControllingPlayer() == ThePlayerList->getLocalPlayer()) {
        ++this->startObjectsLocal;
    }
}

void TestMapImpl::noteObjectContents(UnsignedInt count) {
    this->objectContents += count;
}

void TestMapImpl::noteObjectContentsRefused(const Object& containerObject, std::string_view reason) {
    ++this->objectContentsRefused;
    if (this->testPlay) {
        std::cerr << std::format("TEST_MAP object_contents_refused object={:d} template={} reason='{}'\n",
                                 static_cast<UnsignedInt>(containerObject.getID()),
                                 containerObject.getTemplate()->getName().str(),
                                 reason);
    }
}

void TestMapImpl::noteStartingCamera(std::string_view waypointName) {
    if (this->testPlay && this->reportsPlayers()) {
        std::cerr << std::format("TEST_MAP starting_camera waypoint={}\n", waypointName);
    }
}

void TestMapImpl::noteObjectDied(const Object& object, const DamageInfo& damageInfo) {
    if (this->testPlay && this->testMapSettings.deathLog) {
        this->testMapDeathLog.print(object, damageInfo);
    }
}

Bool TestMapImpl::reportsPlayers() const {
    return this->testMapSettings.result || this->testMapSettings.deathLog || this->testMapSettings.team.isNotEmpty();
}

bool TestMapImpl::expectsLocalObjects() const {
    if (TheGameInfo == nullptr || ThePlayerTemplateStore == nullptr) {
        return true;
    }
    const Int localSlotIndex = TheGameInfo->getLocalSlotNum();
    const GameSlot* localSlot = localSlotIndex >= 0 ? TheGameInfo->getConstSlot(localSlotIndex) : nullptr;
    if (localSlot == nullptr) {
        return true;
    }
    // An observer (-testMapFaction observer) has no objects; GameLogic gives it a start position only for its camera.
    if (localSlot->getOriginalPlayerTemplate() == PLAYERTEMPLATE_OBSERVER) {
        return false;
    }
    const PlayerTemplateIndexesImpl playerTemplateIndexes(*ThePlayerTemplateStore);
    const LobbySlotRules lobbySlotRules(TheGameInfo->getMapSlotRules(), playerTemplateIndexes);
    const GameStartSlotRules gameStartSlotRules(lobbySlotRules);
    return gameStartSlotRules.placesStartingObjects(localSlotIndex, localSlot->getStartPos());
}

Bool TestMapImpl::isRequested() const {
    return this->testMapSettings.map.isNotEmpty();
}

Bool TestMapImpl::isTestPlay() const {
    return this->testPlay;
}

Bool TestMapImpl::start(Bool toCommandList) {
    const MapMetaData* mapMetaData = this->testMapGameStarter.findMap(this->testMapSettings.map);
    if (mapMetaData == nullptr) {
        std::cerr << std::format("TEST_MAP error: map '{}' not found (user maps: {})\n",
                                 this->testMapSettings.map.str(),
                                 TheMapCache ? TheMapCache->getUserMapDir().str() : "?");
        return FALSE;
    }

    if (TheGameLogic->isInGame()) {
        TheGameLogic->clearGameData(FALSE);
    }
    this->startObjectsLocal = 0;
    this->startObjects = 0;
    this->startObjectsSkipped = 0;
    this->testPlay = TRUE;

    this->testMapGameStarter.startGame(*mapMetaData, this->testMapSettings, toCommandList);
    return TRUE;
}

void TestMapImpl::startQueued() {
    if (!this->isRequested()) {
        return;
    }
    this->start(FALSE);
    this->testMapSettings.map.clear();
}

Bool TestMapImpl::runFrames(UnsignedInt frames) {
    try {
        // The first updates run the new game message, which loads the map, and its first frame.
        // Each frame passes the message stream on to the command list
        // as GameEngine::update does, so the logic CRC messages reach the recorder and the game's replay
        // (the replay of a -headless test map) has them: replay playback compares them.
        for (Int i = 0; i < 10 && TheGameLogic->getFrame() < 1 && !TheGameEngine->getQuitting(); ++i) {
            TheGameClient->updateHeadless();
            TheMessageStream->propagateMessages();
            TheGameLogic->UPDATE();
        }
        if (!TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || TheGameLogic->getFrame() < 1) {
            std::cerr << "TEST_MAP error: the map did not start\n";
            return FALSE;
        }
        const EndMapReport endMapReport;
        endMapReport.print();
        if (this->reportsPlayers()) {
            this->testMapPlayerReport.print();
        }

        // The objects of the map itself (and the players' starting buildings and units).
        this->loadedObjects = 0;
        for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
            ++this->loadedObjects;
        }
        Bool saved = FALSE;
        Bool rallied = !this->testMapRallyPoint.isRequested();
        // -testMapAgent: the playing program's view and orders.
        std::unique_ptr<TestMapAgentChannel> agentChannel;
        if (this->testMapSettings.agentFrames > 0) {
            agentChannel = std::make_unique<TestMapAgentChannel>(std::cin,
                                                                 std::cout,
                                                                 UnsignedInt(this->testMapSettings.agentFrames),
                                                                 this->testMapSettings.agentCounters.str());
        }
        // -testMapRealTime: each frame starts at its time of a game at normal speed.
        const std::chrono::steady_clock::duration frameDuration =
            std::chrono::microseconds(1000000 / LOGICFRAMES_PER_SECOND);
        std::chrono::steady_clock::time_point nextFrame = std::chrono::steady_clock::now();
        while (TheGameLogic->getFrame() < frames && !TheGameEngine->getQuitting()) {
            if (this->testMapSettings.realTime) {
                std::this_thread::sleep_until(nextFrame);
                nextFrame = std::max(nextFrame + frameDuration, std::chrono::steady_clock::now() - frameDuration);
            }
            if (!rallied && TheGameLogic->getFrame() >= this->testMapRallyPoint.frame()) {
                rallied = TRUE;
                this->testMapRallyPoint.send();
            }
            this->updateOrders();
            if (agentChannel) {
                agentChannel->update(TheGameLogic->getFrame());
                if (agentChannel->hasQuit()) {
                    break;
                }
            }
            if (!saved && this->testMapSettings.saveFrame > 0 &&
                TheGameLogic->getFrame() >= static_cast<UnsignedInt>(this->testMapSettings.saveFrame)) {
                saved = TRUE;
                if (!this->testMapSaveLoadCheck.saveAndLoad()) {
                    return FALSE;
                }
            }
            // A headless frame is a frame of the frame hitch log too
            // (Common/FrameHitchLog.h): the logic's stalls of a test map are found without a window.
            TheFrameHitchLog.beginFrame();
            TheGameClient->updateHeadless();
            {
                FrameHitchScope frameHitchScope(TheFrameHitchLog, "MessageStream");
                TheMessageStream->propagateMessages();
            }
            TheGameLogic->UPDATE();
            TheFrameHitchLog.endFrame(TheGameLogic->getFrame(), TRUE);
            this->testMapFrameCrcReport.print();
            // -testMapResult: the run ends when the game is decided.
            if (this->testMapSettings.result && this->testMapResultReport.isDecided()) {
                break;
            }
        }
    } catch (const INIException& iniException) {
        // A malformed map ends the game here as GameEngine::execute
        // ends it in a windowed game (a map.ini, or an END map's trigger rows, END-TRIGGERS-DESIGN.md 10.1).
        std::cerr << std::format("TEST_MAP error: the map load failed: {}\n",
                                 iniException.mFailureMessage ? iniException.mFailureMessage : "")
                  << std::flush;  // before the crash
        if (iniException.mFailureMessage) {
            RELEASE_CRASH((iniException.mFailureMessage));
        } else {
            RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
        }
    }
    return TRUE;
}

void TestMapImpl::updateOrders() {
    if (!this->testPlay || TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame()) {
        return;
    }
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (frame == this->ordersFrame) {
        return;
    }
    this->ordersFrame = frame;
    if (this->testMapSettings.build.isNotEmpty()) {
        this->testMapBuildOrders.send(frame);
    }
    if (this->testMapSettings.roads) {
        this->testMapRoadReport.print(frame);
    }
    if (this->testMapSettings.lookAt.isNotEmpty()) {
        this->testMapCameraOrders.lookAtObjects(frame);
    }
    if (this->testMapSettings.cameraAt.isNotEmpty()) {
        this->testMapCameraOrders.moveCamera(frame);
    }
    if (this->testMapSettings.camera) {
        this->testMapCameraReport.print(frame, TheTacticalView);
    }
    if (this->testMapSettings.attack.isNotEmpty() || this->testMapSettings.attackGround.isNotEmpty()) {
        this->testMapAttackOrders.send(frame);
    }
    if (this->testMapSettings.guard.isNotEmpty()) {
        this->testMapGuardOrders.send(frame);
    }
    if (this->testMapSettings.select.isNotEmpty() || this->testMapSettings.move.isNotEmpty()) {
        this->testMapSelectAndMoveOrders.send(frame);
    }
    if (this->testMapSettings.kill.isNotEmpty()) {
        this->testMapKillOrders.send(frame);
    }
    if (this->testMapSettings.purchaseScience.isNotEmpty()) {
        this->testMapPurchaseScienceOrders.send(frame);
    }
    if (this->testMapSettings.follow.isNotEmpty()) {
        this->testMapFollowKey.press(frame);
    }
    if (this->testMapSettings.shots.isNotEmpty()) {
        this->testMapShotReport.print();
    }
    if (this->testMapSettings.projectiles.isNotEmpty()) {
        this->testMapProjectileReport.print(frame);
    }
    if (this->testMapSettings.trackObjectsFrames > 0 && this->testMapSettings.listObjects.isNotEmpty() &&
        frame % UnsignedInt(this->testMapSettings.trackObjectsFrames) == 0) {
        this->testMapTrackedObjectReport.print(frame);
    }
}

Int TestMapImpl::runHeadless() {
    if (this->testMapSettings.firstMap.isNotEmpty()) {
        const TestMapFirstMap testMapFirstMap(this->testMapSettings.firstMap);
        if (!testMapFirstMap.play()) {
            return 1;
        }
    }
    if (!this->start(TRUE)) {
        return 1;
    }
    this->testMapSettings.map.clear();

    const UnsignedInt frames =
        this->testMapSettings.frames > 0 ? static_cast<UnsignedInt>(this->testMapSettings.frames) : 300u;
    if (!this->runFrames(frames)) {
        return 1;
    }

    Player* localPlayer = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
    Int objects = 0;
    Int localObjects = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        ++objects;
        if (localPlayer && object->getControllingPlayer() == localPlayer) {
            ++localObjects;
        }
    }
    this->testMapGameStateReport.print();
#if RTS_ZEROHOUR
    // The END triggers: the variables and each trigger's state.
    TheEndTriggers->printTestLines();
#endif
    // The logic CRC after the last frame: two builds that load a
    // map the same way give the same value for the same seed and frames.
    std::cerr << std::format("TEST_MAP logic_crc frame={:d} crc={:08X}\n",
                             TheGameLogic->getFrame(),
                             TheGameLogic->getCRC(CRC_RECALC));
    // After the CRC: the cells are only read.
    if (this->testMapSettings.cells.isNotEmpty()) {
        this->testMapCellReport.print(this->testMapSettings.cells.str());
    }
    // After the CRC: the objects are only read.
    if (this->testMapSettings.listObjects.isNotEmpty()) {
        this->testMapObjectListReport.print(this->testMapSettings.listObjects.str());
    }
    if (this->testMapRallyPoint.isRequested()) {
        this->testMapRallyPoint.print();
    }
    if (this->testMapSettings.musicScripts) {
        this->testMapMusicScriptReport.print();
    }
    if (this->testMapSettings.animations.isNotEmpty()) {
        this->testMapAnimationReport.print(this->testMapSettings.animations.str());
    }
    if (this->testMapSettings.audioEvents.isNotEmpty()) {
        this->testMapAudioEventReport.print(this->testMapSettings.audioEvents.str());
    }
    // The replay of the game ends here, with its frame count, as a
    // game that is quit ends it (a test replay can be recorded headless: Tests/replays/macos/README.md).
    if (TheRecorder != nullptr && TheRecorder->getMode() == RECORDERMODETYPE_RECORD) {
        TheRecorder->stopRecording();
    }
    if (this->testMapSettings.reportObject.isNotEmpty()) {
        this->testMapObjectReport.print(this->testMapSettings.reportObject);
    }
    const Bool skirmish = TheGameLogic->getGameMode() == GAME_SKIRMISH;
    const PlayerTemplate* localPlayerTemplate = localPlayer ? localPlayer->getPlayerTemplate() : nullptr;
    // A mission may have no objects at all (a cinematic); a skirmish gives the local player its start. With
    // -testMapResult a decided game is a run that ran to its end, also when the local player lost.
    const Bool decided = this->testMapSettings.result && this->testMapResultReport.isDecided();
    const Bool ok = decided || (TheGameLogic->getFrame() >= frames &&
                                (!skirmish || localObjects > 0 || !this->expectsLocalObjects()));
    if (this->testMapSettings.result) {
        this->testMapResultReport.print(TheGameLogic->getFrame());
    }
    std::cerr << std::format("TEST_MAP {} frames={:d} mode={} players={:d} loaded_objects={:d} objects={:d} "
                             "local_objects={:d} local_faction={} object_contents={:d} object_contents_refused={:d}"
                             " start_owned_local={:d} start_owned={:d} start_owned_skipped={:d}\n",
                             ok ? "ok" : "error",
                             TheGameLogic->getFrame(),
                             skirmish ? "skirmish" : "single_player",
                             ThePlayerList ? ThePlayerList->getPlayerCount() : 0,
                             this->loadedObjects,
                             objects,
                             localObjects,
                             localPlayerTemplate ? localPlayerTemplate->getName().str() : "-",
                             this->objectContents,
                             this->objectContentsRefused,
                             this->startObjectsLocal,
                             this->startObjects,
                             this->startObjectsSkipped);
    // -testMapThen: the next map in the same process (start clears the game data).
    if (this->testMapSettings.thenMap.isNotEmpty()) {
        this->testMapSettings.map = this->testMapSettings.thenMap;
        this->testMapSettings.thenMap.clear();
        std::cerr << std::format("TEST_MAP then map={}\n", this->testMapSettings.map.str());
        const Int nextResult = this->runHeadless();
        return ok ? nextResult : 1;
    }
    return ok ? 0 : 1;
}
