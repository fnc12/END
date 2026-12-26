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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/CampaignTest.h"

#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/INIException.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/RandomValue.h"
#include "GameClient/CampaignManager.h"
#include "GameClient/GameClient.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

#include "PlatformProcessMemory.h"

#include <cstdio>

CampaignTest TheCampaignTest;

Bool CampaignTest::isRequested() const {
    return this->settings.campaign.isNotEmpty() && !this->started;
}

Bool CampaignTest::selectCampaign() {
    this->started = TRUE;
    TheCampaignManager->setCampaign(this->settings.campaign);
    const Campaign* campaign = TheCampaignManager->getCurrentCampaign();
    if (campaign == nullptr || TheCampaignManager->getCurrentMission() == nullptr) {
        this->failure.format("no campaign '%s' in Campaign.ini", this->settings.campaign.str());
        this->failed = TRUE;
        return FALSE;
    }
    this->missionNumber = 1;
    while (this->missionNumber < this->settings.firstMission && TheCampaignManager->gotoNextMission() != nullptr) {
        ++this->missionNumber;
    }
    this->mission = TheCampaignManager->getCurrentMission();
    if (this->mission == nullptr) {
        this->failure.format("campaign '%s' has no mission %d",
                             this->settings.campaign.str(),
                             this->settings.firstMission);
        this->failed = TRUE;
        return FALSE;
    }
    Int difficulty = this->settings.difficulty;
    if (difficulty < DIFFICULTY_EASY || difficulty > DIFFICULTY_HARD) {
        difficulty = DIFFICULTY_NORMAL;
    }
    TheCampaignManager->setGameDifficulty(static_cast<GameDifficulty>(difficulty));
    TheCampaignManager->SetVictorious(FALSE);
    return TRUE;
}

Bool CampaignTest::startMission(Bool toCommandList) {
    const AsciiString map = TheCampaignManager->getCurrentMap();
    fprintf(stderr,
            "CAMPAIGN_TEST start campaign=%s mission=%d name=%s map='%s'\n",
            this->settings.campaign.str(),
            this->missionNumber,
            this->mission->m_name.str(),
            map.str());
    fflush(stderr);
    // As the campaign starts a mission (the main menu's difficulty buttons, the score screen's Continue button):
    // the mission's map as the pending file and a single player game with the campaign's difficulty.
    TheWritableGlobalData->m_pendingFile = map;
    GameMessage* message = toCommandList ? newInstance(GameMessage)(GameMessage::MSG_NEW_GAME)
                                         : TheMessageStream->appendMessage(GameMessage::MSG_NEW_GAME);
    message->appendIntegerArgument(GAME_SINGLE_PLAYER);
    message->appendIntegerArgument(TheCampaignManager->getGameDifficulty());
    message->appendIntegerArgument(TheCampaignManager->getRankPoints());
    if (toCommandList) {
        TheCommandList->appendMessage(message);
    }
    InitRandom(this->settings.seed);
    return TRUE;
}

void CampaignTest::printMission() const {
    Player* localPlayer = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
    Int objects = 0;
    Int localObjects = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        ++objects;
        if (localPlayer != nullptr && object->getControllingPlayer() == localPlayer) {
            ++localObjects;
        }
    }
    const Platform::ProcessMemory processMemory = Platform::GetProcessMemory();
    fprintf(stderr,
            "CAMPAIGN_TEST mission campaign=%s mission=%d name=%s map='%s' frames=%u objects=%d local_objects=%d"
            " crc=%08X virtual_mb=%llu resident_mb=%llu largest_free_mb=%llu\n",
            this->settings.campaign.str(),
            this->missionNumber,
            this->mission->m_name.str(),
            TheGlobalData->m_mapName.str(),
            TheGameLogic->getFrame(),
            objects,
            localObjects,
            TheGameLogic->getCRC(CRC_RECALC),
            static_cast<unsigned long long>(processMemory.virtualBytes >> 20),
            static_cast<unsigned long long>(processMemory.residentBytes >> 20),
            static_cast<unsigned long long>(processMemory.largestFreeBlockBytes >> 20));
    fflush(stderr);
}

Bool CampaignTest::finishMission() {
    ++this->missionsPlayed;
    // What the score screen does after a won mission (finishSinglePlayerInit), then the game data is cleared as
    // the end of a game clears it, and the next mission loads into the same process.
    TheCampaignManager->SetVictorious(TRUE);
    TheCampaignManager->gotoNextMission();
    // The mission's scripts may have ended the game in its last frame (a victory or defeat: ScriptEngine's end game
    // timer, GameLogic::exitGame): that MSG_CLEAR_GAME_DATA is for this mission, not for the next one.
    TheMessageStream->propagateMessages();
    TheCommandList->reset();
    if (TheGameLogic->isInGame()) {
        TheGameLogic->clearGameData(FALSE);
    }
    TheCampaignManager->SetVictorious(FALSE);
    this->mission = TheCampaignManager->getCurrentMission();
    ++this->missionNumber;
    const Bool enough = this->settings.missions > 0 && this->missionsPlayed >= this->settings.missions;
    if (this->mission == nullptr || enough) {
        this->done = TRUE;
        return FALSE;
    }
    return TRUE;
}

Bool CampaignTest::runMissionHeadless() {
    const UnsignedInt frames = this->settings.frames > 0 ? static_cast<UnsignedInt>(this->settings.frames) : 300u;
    this->lastFrame = 0;
    try {
        // The first updates run the new game message, which loads the map, and its first frame (as TestMap does).
        // Not by the frame alone: a game its scripts ended leaves the frame counter at 1 (the logic update that
        // cleared the game data went on counting), so the new mission is started when the logic is in a game again.
        for (Int i = 0;
             i < 10 && (!TheGameLogic->isInGame() || TheGameLogic->getFrame() < 1) && !TheGameEngine->getQuitting();
             ++i) {
            TheGameClient->updateHeadless();
            TheMessageStream->propagateMessages();
            TheGameLogic->UPDATE();
        }
        if (!TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || TheGameLogic->getFrame() < 1) {
            this->failure.format("mission %d (%s) did not start", this->missionNumber, this->mission->m_name.str());
            return FALSE;
        }
        while (TheGameLogic->getFrame() < frames && !TheGameEngine->getQuitting() && TheGameLogic->isInGame()) {
            this->lastFrame = TheGameLogic->getFrame();
            TheGameClient->updateHeadless();
            TheMessageStream->propagateMessages();
            TheGameLogic->UPDATE();
        }
    } catch (INIException& exception) {
        this->failure.format("mission %d (%s): the map load failed: %s",
                             this->missionNumber,
                             this->mission->m_name.str(),
                             exception.mFailureMessage ? exception.mFailureMessage : "");
        return FALSE;
    }
    if (!TheGameLogic->isInGame()) {
        // The mission's scripts ended the game (a won or lost mission ends this way): it loaded and ran, which is
        // what is tested; said in the line. A game that ended right at its start did not run.
        fprintf(stderr,
                "CAMPAIGN_TEST mission campaign=%s mission=%d name=%s map='%s' frames=%u ended=script\n",
                this->settings.campaign.str(),
                this->missionNumber,
                this->mission->m_name.str(),
                TheGlobalData->m_mapName.str(),
                this->lastFrame);
        fflush(stderr);
        if (this->lastFrame < 2) {
            this->failure.format("mission %d (%s) ended at frame %u",
                                 this->missionNumber,
                                 this->mission->m_name.str(),
                                 this->lastFrame);
            return FALSE;
        }
        return TRUE;
    }
    printMission();
    if (TheGameLogic->getFrame() < frames) {
        this->failure.format("mission %d (%s) stopped at frame %u",
                             this->missionNumber,
                             this->mission->m_name.str(),
                             TheGameLogic->getFrame());
        return FALSE;
    }
    return TRUE;
}

Int CampaignTest::printResult() const {
    const Bool ok = !this->failed;
    fprintf(stderr,
            "CAMPAIGN_TEST %s campaign=%s missions=%d%s%s\n",
            ok ? "ok" : "error",
            this->settings.campaign.str(),
            this->missionsPlayed,
            ok ? "" : " reason=",
            ok ? "" : this->failure.str());
    fflush(stderr);
    return ok ? 0 : 1;
}

Int CampaignTest::runHeadless() {
    if (selectCampaign()) {
        do {
            startMission(TRUE);
            if (!runMissionHeadless()) {
                this->failed = TRUE;
                break;
            }
        } while (finishMission());
    }
    return printResult();
}

void CampaignTest::startQueued() {
    if (!isRequested()) {
        return;
    }
    if (!selectCampaign()) {
        printResult();
        if (this->settings.quitWhenDone) {
            TheGameEngine->setQuitting(TRUE);
        }
        return;
    }
    if (TheGameLogic->isInGame()) {
        TheGameLogic->clearGameData(FALSE);
    }
    startMission(FALSE);
}

void CampaignTest::updateWindowed() {
    if (!this->started || this->done || this->failed || TheGlobalData->m_headless) {
        return;
    }
    if (TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() ||
        TheGameLogic->isLoadingMap()) {
        return;
    }
    const UnsignedInt frames = this->settings.frames > 0 ? static_cast<UnsignedInt>(this->settings.frames) : 300u;
    if (TheGameLogic->getFrame() < frames) {
        return;
    }
    printMission();
    if (finishMission()) {
        startMission(FALSE);
        return;
    }
    printResult();
    if (this->settings.quitWhenDone) {
        TheGameEngine->setQuitting(TRUE);
    }
}
