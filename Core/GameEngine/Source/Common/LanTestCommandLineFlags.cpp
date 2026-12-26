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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/LanTestCommandLineFlags.h"

#include "Common/BotRoomConfiguration.h"
#include "Common/CommandLineArguments.h"
#include "Common/GlobalData.h"
#include "Common/LanTest.h"

#include <array>

// -lanTest: a LAN game without a window (Common/LanTest.h).
void parseLanTest(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> role = arguments.next()) {
        if (*role == "host") {
            TheLanTest.settings.role = LanTestRole::host;
        } else if (*role == "join") {
            TheLanTest.settings.role = LanTestRole::join;
        }
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        // Not a "multi instance" client (as -testMap is): that puts a 127.0.0.x address of its own first in the
        // adapter list, and on Windows it is then the only one, so the lobby would not pick what a player's does.
    }
}

void parseLanTestName(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.name);
}

void parseLanTestMap(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.map);
}

void parseLanTestPlayers(CommandLineArguments& arguments) {
    arguments.readInteger(TheLanTest.settings.players);
}

void parseLanTestAI(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.ai);
}

void parseLanTestSlots(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.slots);
}

void parseLanTestSeed(CommandLineArguments& arguments) {
    arguments.readInteger(TheLanTest.settings.seed);
}

void parseLanTestFrames(CommandLineArguments& arguments) {
    arguments.readInteger(TheLanTest.settings.frames);
}

void parseLanTestCRCInterval(CommandLineArguments& arguments) {
    arguments.readInteger(TheLanTest.settings.crcInterval);
}

void parseLanTestLocalIP(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.localIP);
}

void parseLanTestJoinIP(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.joinIP);
}

// -lanTestEndBuild <identity> (Common/LanTest.h).
void parseLanTestEndBuild(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.endBuild);
}

void parseLanTestTimeout(CommandLineArguments& arguments) {
    arguments.readInteger(TheLanTest.settings.timeoutSeconds);
}

void parseLanTestCount(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.count);
}

void parseLanTestBot(CommandLineArguments& arguments) {
    TheLanTest.settings.bot = TRUE;
}

void parseLanTestQuit(CommandLineArguments& arguments) {
    TheLanTest.settings.quitWhenDone = TRUE;
}

// -lanTestSignIn <stored|telegram|apple|google>: the END bot host signs in to the
// relay as an account (Common/LanTest.h).
void parseLanTestSignIn(CommandLineArguments& arguments) {
    arguments.readText(TheLanTest.settings.signIn);
}

// -lanTestSurrender: the player surrenders after its last frame (Common/LanTest.h).
void parseLanTestSurrender(CommandLineArguments& arguments) {
    TheLanTest.settings.surrender = TRUE;
}

// -botRoom <1v1|2v2|ffa>-<easy|medium|hard>: an END bot pool room, a dedicated
// headless host signed in with its stored token that waits for one person for ever and plays to the end
// (Common/BotRoomConfiguration.h, Common/LanTest.h). Options after it still change its settings.
void parseBotRoom(CommandLineArguments& arguments) {
    const std::optional<std::string_view> botRoom = arguments.next();
    if (!botRoom.has_value()) {
        return;
    }
    LanTestSettings& settings = TheLanTest.settings;
    settings.botRoom.set(botRoom->data(), static_cast<int>(botRoom->size()));
    BotRoomConfiguration configuration;
    settings.botRoomValid = configuration.parse(*botRoom);
    if (!settings.botRoomValid) {
        return;
    }
    settings.role = LanTestRole::host;
    settings.players = configuration.humans();
    settings.ai = configuration.computerPlayers().c_str();
    settings.slots = configuration.slots().c_str();
    settings.frames = 0;
    settings.timeoutSeconds = 0;
    settings.dedicatedHost = TRUE;
    if (settings.signIn.isEmpty()) {
        settings.signIn = "stored";
    }
}

static const auto lanTestParameters = std::to_array<CommandLineParam>({
    // A LAN game without a window, for tests (Common/LanTest.h)
    {"-lanTest", parseLanTest},
    {"-lanTestName", parseLanTestName},
    {"-lanTestMap", parseLanTestMap},
    {"-lanTestPlayers", parseLanTestPlayers},
    {"-lanTestAI", parseLanTestAI},
    {"-lanTestSlots", parseLanTestSlots},
    {"-lanTestSeed", parseLanTestSeed},
    {"-lanTestFrames", parseLanTestFrames},
    {"-lanTestCRCInterval", parseLanTestCRCInterval},
    {"-lanTestLocalIP", parseLanTestLocalIP},
    {"-lanTestJoinIP", parseLanTestJoinIP},
    {"-lanTestEndBuild", parseLanTestEndBuild},
    {"-lanTestTimeout", parseLanTestTimeout},
    {"-lanTestCount", parseLanTestCount},
    {"-lanTestQuit", parseLanTestQuit},
    {"-botRoom", parseBotRoom},
    {"-lanTestBot", parseLanTestBot},
    {"-lanTestSignIn", parseLanTestSignIn},
    {"-lanTestSurrender", parseLanTestSurrender},
});

std::span<const CommandLineParam> lanTestParametersForStartup() {
    return lanTestParameters;
}
