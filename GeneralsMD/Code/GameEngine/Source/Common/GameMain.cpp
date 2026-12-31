/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// GameMain.cpp
// The main entry point for the game
// Author: Michael S. Booth, April 2001

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/FramePacer.h"
#include "Common/FrameHitchLog.h"
#include "Common/GameEngine.h"
#include "Common/ReplaySimulation.h"
#include "Common/CampaignTest.h"
#include "Common/LanNamesCheck.h"
#include "Common/MapListReport.h"
#include "Common/LanTest.h"
#include "Common/TestMap.h"
#include "GameClient/Display.h"

/**
 * This is the entry point for the game system.
 */
Int GameMain() {
    // The engine's Int, a name without an abbreviation.
    Int exitCode = 0;
    // -listMaps: the map dialog's lists from an engine that makes only the file
    // systems and the game's strings (Common/MapListReport.h).
    if (MapListReport::isRequested()) {
        TheGameEngine = CreateGameEngine();
        TheGameEngine->initForMapLists();
        const MapListReport mapListReport;
        exitCode = mapListReport.run();
        delete TheGameEngine;
        TheGameEngine = nullptr;
        return exitCode;
    }
    // initialize the game engine using factory function
    TheFramePacer = new FramePacer();
    TheFramePacer->enableFramesPerSecondLimit(TRUE);
    TheGameEngine = CreateGameEngine();
    TheGameEngine->init();

    if (!TheGlobalData->m_simulateReplays.empty()) {
        exitCode =
            ReplaySimulation::simulateReplays(TheGlobalData->m_simulateReplays, TheGlobalData->m_simulateReplayJobs);
    }
    // -headless -testMap: load the map, run its frames and exit.
    // -headless -lanTest: a LAN game without a window (Common/LanTest.h).
    else if (TheGlobalData->m_headless && TheLanTest.isRequested()) {
        exitCode = TheLanTest.runHeadless();
    }
    // -headless -lanNamesCheck: long names through the game options (Common/LanNamesCheck.h).
    else if (TheGlobalData->m_headless && TheGlobalData->m_commandLineData.lanNamesCheck) {
        LanNamesCheck lanNamesCheck;
        exitCode = lanNamesCheck.run();
    }
    // -headless -campaignTest: a campaign's missions in one process (Common/CampaignTest.h).
    else if (TheGlobalData->m_headless && TheCampaignTest.isRequested()) {
        exitCode = TheCampaignTest.runHeadless();
    } else if (TestMap* testMap = TheGameEngine->getTestMap();
               TheGlobalData->m_headless && testMap != nullptr && testMap->isRequested()) {
        exitCode = testMap->runHeadless();
    } else {
        // The game itself, until the player quits.
        TheGameEngine->execute();
        // The old TV's switch-off over the last frame before the window closes, whatever way the player quit:
        // the main menu's Exit, the quit menu, Alt+F4, the window's close button, Cmd+Q (Display::playCrtPowerOff).
        if (Display* display = TheDisplay) {
            display->playCrtPowerOff();
        }
    }

    // The frame hitch log's summary of the run (Common/FrameHitchLog.h).
    TheFrameHitchLog.close();

    // since execute() returned, we are exiting the game
    delete TheFramePacer;
    TheFramePacer = nullptr;
    delete TheGameEngine;
    TheGameEngine = nullptr;

    return exitCode;
}
