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

#include "Common/AsciiString.h"

// GeneralsX @feature fnc12 07/12/2026 The command line of a campaign test (Common/CampaignTest.h).
struct CampaignTestSettings
{
	AsciiString campaign;        // -campaignTest: a campaign of Campaign.ini (USA, GLA, China, ...)
	Int firstMission = 1;        // -campaignTestMission: the mission to start with, 1-based
	Int missions = 0;            // -campaignTestMissions: how many missions to play (0: to the campaign's end)
	Int frames = 300;            // -campaignTestFrames: the logic frames of each mission
	Int difficulty = 1;          // -campaignTestDifficulty: 0 easy, 1 normal, 2 hard
	Int seed = 1;                // -campaignTestSeed: the random seed of each mission
	Bool quitWhenDone = FALSE;   // -campaignTestQuit: a windowed game quits after the last mission
};
