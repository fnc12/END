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

#include "Common/LanTestProgress.h"
#include "Common/LanTestSettings.h"

class LANGameInfo;

// GeneralsX @feature fnc12 07/12/2026 A LAN game without a window, for tests: several game instances (on one
// network, each with its own address: containers, machines, VMs) meet in the stock LAN lobby (TheLAN, the
// lobby's broadcasts or a direct join), the host picks the map, fills computer slots and starts; the map is
// transferred to whoever lacks it (an .endmap as one file), every instance loads it and the game runs on the
// real network code (TheNetwork: lockstep, run-ahead, the players' CRC checks) for -lanTestFrames frames.
//   -headless -lanTest host|join      the role
//   -lanTestName <name>               the player's name
//   -lanTestMap <text>                (host) the map: the first map list entry whose path contains the text
//   -lanTestPlayers <n>               (host) wait for n humans (the host included) before the start
//   -lanTestAI <easy;medium;hard>     (host) a computer player per item, in the slots after the humans
//   -lanTestSlots <faction:start:team;...>  (host) each slot's faction (or Random, Observer), start position
//                                     (1-based, 0 random) and team (1-based, 0 none), in slot order
//   -lanTestSeed <n>, -lanTestFrames <n>, -lanTestCRCInterval <n>, -lanTestTimeout <seconds>
//   -lanTestLocalIP <a.b.c.d>         the adapter to play on (otherwise as the lobby picks it)
//   -lanTestJoinIP <a.b.c.d>          (join) join the host directly ("Direct Connect"), no broadcast needed
//   -lanTestCount <prefix;...>        objects whose template starts with a prefix, counted per player at the end
//   -lanTestQuit                      (windowed) quit after the last frame
//   -lanTestBot                       the local player gives orders as clicks do (units from each producer, attack moves)
// Output lines (stderr): "LAN_TEST lobby ...", "LAN_TEST start ...", "LAN_TEST map ...", the TEST_MAP end_map
// line, "LAN_TEST crc frame=F crc=X" every -lanTestCRCInterval frames, "LAN_TEST player ...", "LAN_TEST count
// ...", "LAN_TEST network ..." (run-ahead, frame rate, stalls, relay round trip) and the last line "LAN_TEST ok|error ...".
// With -onlineServer <url> the game first joins the END relay ("LAN_TEST online ...") and plays over it.
// Exit code 0 only when the game ran all frames and the network
// saw no CRC mismatch.
class LanTest
{
public:
	LanTestSettings settings;

	Bool isRequested() const;

	// -headless: the lobby, the game and the result; returns the exit code.
	Int runHeadless();

	// A windowed game (-lanTest without -headless), once per GameEngine::update: the real lobby menus are opened
	// and driven as a player clicks them, then the game is watched like a headless one (the same output lines);
	// with -lanTestQuit the game quits after the last frame.
	void updateWindowed();

private:
	// -onlineServer: join the END relay before the lobby; FALSE (after an error line) when it fails.
	Bool connectOnline();
	// The "LAN_TEST network" line.
	void printNetwork() const;
	// One pass of the headless lobby; TRUE once the game is starting (TheNetwork exists).
	Bool updateLobby();
	// Host, or look for a game and join it.
	void updateLobbyRequests();
	// What the game options menu's init does, headless; TRUE once the game is starting.
	Bool updateHeadlessGameOptions();
	void updateHost(LANGameInfo &game);
	void updateJoiner(LANGameInfo &game);
	void setUpHostedGame(LANGameInfo &game);
	void applySlotSettings(LANGameInfo &game);
	Bool slotSettingsApplied(const LANGameInfo &game) const;
	Int humanCount(const LANGameInfo &game) const;
	void printGameStart(const LANGameInfo &game);

	// The game after the start: TRUE when it ran all frames.
	Bool runGame();
	// The output lines of the running game, and whether it is over.
	LanTestProgress observeGame();
	// The last lines; returns the exit code.
	Int printResult(Bool ranAllFrames) const;
	void sendBotOrders(UnsignedInt frame);
	void printPlayers() const;
	void printCounts() const;

	UnsignedInt lastRequestTime = 0;
	UnsignedInt lastAcceptTime = 0;
	UnsignedInt allJoinedTime = 0;
	Bool gameCreated = FALSE;
	Bool gameJoined = FALSE;
	Bool slotsApplied = FALSE;
	UnsignedInt startPressedTime = 0;
	Bool hadMapBeforeStart = FALSE;
	Bool sawCRCMismatch = FALSE;
	UnsignedInt mismatchFrame = 0;
	UnsignedInt startTime = 0;
	UnsignedInt gameStartTime = 0;
	UnsignedInt lastProgressTime = 0;
	UnsignedInt lastFrame = 0;
	UnsignedInt printedFrame = 0;
	UnsignedInt endTime = 0;
	UnsignedInt stalledMilliseconds = 0;
	UnsignedInt loadedTime = 0;
	Bool loaded = FALSE;
	Bool lobbyOpened = FALSE;
	Bool nameSet = FALSE;
	Bool hostSetUp = FALSE;
	Bool gameStartPrinted = FALSE;
	Bool windowedDone = FALSE;
};

extern LanTest TheLanTest;
