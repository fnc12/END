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

#include "Common/LanTestProgress.h"
#include "Common/LanTestSettings.h"

#include <string_view>

class LANGameInfo;
class MapMetaData;

// A LAN game without a window, for tests: several game instances (on one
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
//   -lanTestEndBuild <identity>       the lobby tells others it is that END build
//                                     (GameNetwork/EndLobbyBuild.h): a test of two builds in one relay room
//   -lanTestCount <prefix;...>        objects whose template starts with a prefix, counted per player at the end
//   -lanTestQuit                      (windowed) quit after the last frame
//   -lanTestBot                       the local player gives orders as clicks do (units from each producer, attack moves)
// Output lines (stderr): "LAN_TEST lobby ...", "LAN_TEST start ...", "LAN_TEST map ...", the TEST_MAP end_map
// line, "LAN_TEST crc frame=F crc=X" every -lanTestCRCInterval frames, "LAN_TEST player ...", "LAN_TEST count
// ...", "LAN_TEST network ..." (run-ahead, frame rate, stalls, relay round trip) and the last line "LAN_TEST ok|error ...".
// With -onlineServer <url> the game first joins the END relay ("LAN_TEST online ...") and plays over it.
// Exit code 0 only when the game ran all frames and the network
// saw no CRC mismatch.
//
// The END bot host: a headless host in the real online lobby that people play
// against (real network tests now, lobby fillers on the server later), for example
//   -headless -noaudio -userDataDir ~/ENDBot -lanTest host -lanTestSignIn stored -lanTestAI hard
//   -lanTestSlots Observer -lanTestPlayers 2 -lanTestFrames 0 -lanTestTimeout 0
//   -lanTestSignIn <mode>             sign in to the relay as an account instead of the development login, from the
//                                     refresh token in <user data>/EndOnlineSignIn.json (end_online::SignInFlow, the
//                                     file the game's sign-in window keeps; it rotates on every use). "stored": only
//                                     that token; "telegram", "apple", "google": without a usable token a new login,
//                                     whose links are printed ("LAN_TEST sign_in open=...") for a person to confirm.
//                                     A signed-in host without -lanTestName is named "[BOT] <map> <difficulty>"
//                                     (Common/BotRoomName.h): the lobby lists a game under its host's name.
//   -lanTestFrames 0                  play until the game is over (one side won: VictoryConditions' end frame,
//                                     "LAN_TEST game_over ..."), not a fixed number of frames; or until no human
//                                     player is left in it (each one disconnected: left the game, or dropped by the
//                                     disconnect manager; or defeated: surrendered), "LAN_TEST game_end reason=no_humans
//                                     ...": the computers would fight on for nobody (13/12/2026). A won game that ends
//                                     by itself in the seconds after it (the end game timer of the victory and defeat
//                                     screens) ends the run the same way, "LAN_TEST game_ended ..."
//   -lanTestTimeout 0                 wait in the lobby for ever (until -lanTestPlayers humans are in)
//   -lanTestSlots Observer            the host watches (its own slot is set before anybody joins); an empty item
//                                     ("Observer;;Random") leaves that slot as its player chose it
//   -lanTestMap omitted               the Hormuz map when there is one, else the first map for all the players
//   -lanTestSurrender                 (a test's human) after the last frame the player surrenders as the quit menu's
//                                     Surrender does, so the others' game ends
//
// The END bot pool's rooms (scripts/server/bot-pool/): one option for a whole room,
//   -headless -noaudio -userDataDir <bot folder> -botRoom <1v1|2v2|ffa>-<easy|medium|hard> [-lanTestMap <text>]
//   -botRoom <name>                   (Common/BotRoomConfiguration.h) a host signed in with its stored token
//                                     (-lanTestSignIn stored unless given), -lanTestPlayers 2, the room's computers and
//                                     slot settings, -lanTestFrames 0, -lanTestTimeout 0; options after it still apply.
//                                     The host is a dedicated host (GameInfo::hasDedicatedHost): it observes, nobody
//                                     sees it among the players, and the lobby lists the room by its title,
//                                     "[BOT] vs Hard AI · 1v1 · Straight to Hormuz" (LANGameInfo::getListedName).
//   -lanTestSlots "::1"               an empty field is not set by the host: the slot keeps its player's army, start
//                                     or team (the 2v2 room puts the person on team 1 that way)
// Output lines for it: "LAN_TEST lobby_game listed=..." (a joiner: the lobby's list entry of the game it joins),
// "LAN_TEST room listed=... dedicated_host=yes|no" and "LAN_TEST slot ... shown=yes|no" at the start.
class LanTest {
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
    // -lanTestSignIn: sign in as an account and start connecting with its access token; FALSE (after an error line)
    // when the sign-in failed.
    Bool signInOnline(std::string_view url);
    // The host's map: the -lanTestMap one (see LanTestSettings::map); nullptr when there is none.
    const MapMetaData* findHostedMap(AsciiString& mapKey) const;
    // The player's name in the lobby: -lanTestName, the bot's name for a signed-in host, else "Host" or "Joiner".
    UnicodeString lobbyName() const;
    // The "LAN_TEST network" line.
    void printNetwork() const;
    // The "LAN_TEST memory" line: when (lobby, loaded, end), whether the headless
    // game is slim (GlobalData::isHeadlessSlim), its resident memory and the peak so far (Common/ProcessMemory.h).
    void printMemory(std::string_view when) const;
    // One pass of the headless lobby; TRUE once the game is starting (TheNetwork exists).
    Bool updateLobby();
    // Host, or look for a game and join it.
    void updateLobbyRequests();
    // What the game options menu's init does, headless; TRUE once the game is starting.
    Bool updateHeadlessGameOptions();
    void updateHost(LANGameInfo& game);
    void updateJoiner(LANGameInfo& game);
    void setUpHostedGame(LANGameInfo& game);
    void applySlotSettings(LANGameInfo& game);
    Bool slotSettingsApplied(const LANGameInfo& game) const;
    Int humanCount(const LANGameInfo& game) const;
    void printGameStart(const LANGameInfo& game);

    // The game after the start: TRUE when it ran all frames.
    Bool runGame();
    // The output lines of the running game, and whether it is over.
    LanTestProgress observeGame();
    // The last lines; returns the exit code.
    Int printResult(Bool ranAllFrames) const;
    void sendBotOrders(UnsignedInt frame);
    void printPlayers() const;
    void printCounts() const;
    // -lanTestFrames 0: TRUE once one side has won; prints "LAN_TEST game_over ..." once.
    Bool updateGameOver(UnsignedInt frame);
    // -lanTestFrames 0: TRUE once no human player is left in the game (each one
    // disconnected or defeated); prints "LAN_TEST game_end reason=no_humans ..." once. A bot room's host would
    // otherwise simulate the computers' war for hours after the person left an FFA or 2v2 game.
    Bool updateNoHumansLeft(UnsignedInt frame);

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
    Bool surrendered = FALSE;
    Bool gameOver = FALSE;
    Bool noHumansLeft = FALSE;
    Bool lobbyGamePrinted = FALSE;
};

extern LanTest TheLanTest;
