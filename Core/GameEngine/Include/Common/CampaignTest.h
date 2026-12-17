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

#include "Common/CampaignTestSettings.h"

class Mission;

// GeneralsX @feature fnc12 07/12/2026 Plays a campaign's missions one after another in one game process, the
// way a player goes through them: each mission is started as the campaign starts it (CampaignManager's current
// mission, a single player game with the campaign's difficulty), runs -campaignTestFrames logic frames, is
// "won" (CampaignManager::SetVictorious, gotoNextMission, as the score screen does) and its game data is
// cleared before the next mission loads into the same process. So it checks the mission to mission path (the
// state the engine keeps between games, the memory the process holds) and not just each map on its own.
//   -campaignTest <name>              the campaign (Campaign.ini: USA, GLA, China, TRAINING, ...)
//   -campaignTestMission <n>          start with the n-th mission (1-based, default 1)
//   -campaignTestMissions <n>         play n missions (default: to the campaign's end)
//   -campaignTestFrames <n>           logic frames per mission (default 300)
//   -campaignTestDifficulty <easy|normal|hard>
//   -campaignTestSeed <n>             each mission's random seed (default 1)
//   -campaignTestQuit                 (windowed) quit after the last mission
// With -headless the result is printed and the game exits; without it the missions are played in the window
// (with the campaign's load screen and intro movie), which is how the renderer's side of a mission load is
// tested. Output lines (stderr): "CAMPAIGN_TEST mission ..." per mission (its map, frames, objects, logic CRC
// and the process's memory: Platform::ProcessMemory) and the last line "CAMPAIGN_TEST ok|error ...". Exit
// code 0 only when every mission loaded and ran all its frames.
class CampaignTest {
  public:
    CampaignTestSettings settings;

    // TRUE until the first mission was started.
    Bool isRequested() const;

    // -headless: every mission and the result; returns the exit code.
    Int runHeadless();

    // A windowed game: starts the first mission once the client runs (after the intro, as -testMap).
    void startQueued();

    // A windowed game, once per GameEngine::update: the end of a mission and the start of the next.
    void updateWindowed();

  private:
    // Selects the campaign and its first mission to play; FALSE (and prints why) when there is none.
    Bool selectCampaign();

    // Starts the current mission: through TheMessageStream in a window, straight to TheCommandList headless.
    Bool startMission(Bool toCommandList);

    // The frames of one headless mission; FALSE when it did not start or its load failed.
    Bool runMissionHeadless();

    // The "CAMPAIGN_TEST mission ..." line of the mission that is running.
    void printMission() const;

    // The mission is won and its game data cleared; FALSE when the test is over.
    Bool finishMission();

    // The last line; returns the exit code.
    Int printResult() const;

    Bool started = FALSE;
    Bool failed = FALSE;
    Bool done = FALSE;
    Int missionNumber = 0;  // 1-based number of the current mission in its campaign
    Int missionsPlayed = 0;
    UnsignedInt lastFrame = 0;  // the last logic frame of the headless mission that runs
    const Mission* mission = nullptr;
    AsciiString failure;
};

extern CampaignTest TheCampaignTest;
