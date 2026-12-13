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
#include "Common/LanTestRole.h"

// GeneralsX @feature fnc12 07/12/2026 The command line of a headless LAN game test (Common/LanTest.h).
struct LanTestSettings
{
	LanTestRole role = LanTestRole::none;
	AsciiString name;            // -lanTestName: the player's name in the lobby
	AsciiString map;             // -lanTestMap (host): a part of the map's path in the map list, e.g. "straight to hormuz.endmap";
	                             // empty: the Hormuz map when there is one, else the first map for all the players
	Int players = 2;             // -lanTestPlayers (host): the humans in the game, the host included
	AsciiString ai;              // -lanTestAI (host): "easy;medium;hard", one computer player per item
	AsciiString slots;           // -lanTestSlots (host): "faction:start:team;..." per slot in slot order (start 1-based)
	Int seed = 0;                // -lanTestSeed (host): the game's random seed (0: the clock)
	Int frames = 900;            // -lanTestFrames: the logic frames to play; 0: until the game is over (one side won)
	Int crcInterval = 100;       // -lanTestCRCInterval: print the logic CRC every n frames
	AsciiString localIP;         // -lanTestLocalIP: the address of the network adapter to play on
	AsciiString joinIP;          // -lanTestJoinIP (join): join the game at this address directly, no broadcast
	Int timeoutSeconds = 300;    // -lanTestTimeout: give up when the game did not start in this time; 0: wait for ever
	AsciiString count;           // -lanTestCount: "TemplatePrefix;..." objects counted per player at the end
	Bool bot = FALSE;            // -lanTestBot: the local player builds units and attacks, through the network
	Bool quitWhenDone = FALSE;   // -lanTestQuit: a windowed game quits after the last frame
	// GeneralsX @feature fnc12 12/12/2026 The END bot host (Common/LanTest.h).
	AsciiString signIn;          // -lanTestSignIn: stored|telegram|apple|google, the relay as an account, not the development login
	Bool surrender = FALSE;      // -lanTestSurrender: after the last frame the player surrenders (the quit menu's Surrender)
	// GeneralsX @feature fnc12 13/12/2026 The END bot pool's rooms (Common/BotRoomConfiguration.h).
	AsciiString botRoom;         // -botRoom: "1v1-hard", ...; sets the host settings above for that room
	Bool botRoomValid = TRUE;    // FALSE: -botRoom named no room (the game stops with an error line)
	Bool dedicatedHost = FALSE;  // the host observes and is no player of the room (GameInfo::hasDedicatedHost)
	// GeneralsX @feature fnc12 13/12/2026 A lightweight dedicated host's CRC rule (GameLogic/CRCQuorum.h).
	Bool hostSendsNoCRC = FALSE; // -lanTestHostNoCrc (host): the host sends no CRC, as a host that does not simulate
};
