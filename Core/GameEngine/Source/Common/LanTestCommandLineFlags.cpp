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
#include "Common/CommandLineFlagName.h"
#include "Common/CommandLineMemberFlag.h"
#include "Common/GlobalData.h"
#include "Common/LanTestSettings.h"

#include <array>

LanTestCommandLineFlags::LanTestCommandLineFlags(LanTestSettings& lanTestSettings, GlobalData& globalData) :
    lanTestSettings(lanTestSettings), globalData(globalData) {}

bool LanTestCommandLineFlags::parse(std::string_view flag, CommandLineArguments& arguments) {
    static constexpr auto flags = std::to_array<CommandLineMemberFlag<LanTestCommandLineFlags>>({
        // A LAN game without a window, for tests (Common/LanTest.h)
        {"-lanTest", &LanTestCommandLineFlags::parseLanTest},
        {"-lanTestName", &LanTestCommandLineFlags::parseLanTestName},
        {"-lanTestMap", &LanTestCommandLineFlags::parseLanTestMap},
        {"-lanTestPlayers", &LanTestCommandLineFlags::parseLanTestPlayers},
        {"-lanTestAI", &LanTestCommandLineFlags::parseLanTestAI},
        {"-lanTestSlots", &LanTestCommandLineFlags::parseLanTestSlots},
        {"-lanTestSeed", &LanTestCommandLineFlags::parseLanTestSeed},
        {"-lanTestFrames", &LanTestCommandLineFlags::parseLanTestFrames},
        {"-lanTestCRCInterval", &LanTestCommandLineFlags::parseLanTestCRCInterval},
        {"-lanTestLocalIP", &LanTestCommandLineFlags::parseLanTestLocalIP},
        {"-lanTestJoinIP", &LanTestCommandLineFlags::parseLanTestJoinIP},
        {"-lanTestEndBuild", &LanTestCommandLineFlags::parseLanTestEndBuild},
        {"-lanTestTimeout", &LanTestCommandLineFlags::parseLanTestTimeout},
        {"-lanTestCount", &LanTestCommandLineFlags::parseLanTestCount},
        {"-lanTestQuit", &LanTestCommandLineFlags::parseLanTestQuit},
        {"-botRoom", &LanTestCommandLineFlags::parseBotRoom},
        {"-lanTestBot", &LanTestCommandLineFlags::parseLanTestBot},
        {"-lanTestSignIn", &LanTestCommandLineFlags::parseLanTestSignIn},
        {"-lanTestSurrender", &LanTestCommandLineFlags::parseLanTestSurrender},
    });
    for (const CommandLineMemberFlag<LanTestCommandLineFlags>& memberFlag: flags) {
        if (CommandLineFlagName::matches(flag, memberFlag.name)) {
            (this->*memberFlag.handler)(arguments);
            return true;
        }
    }
    return false;
}

// -lanTest: a LAN game without a window (Common/LanTest.h).
void LanTestCommandLineFlags::parseLanTest(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> role = arguments.next()) {
        if (*role == "host") {
            this->lanTestSettings.role = LanTestRole::host;
        } else if (*role == "join") {
            this->lanTestSettings.role = LanTestRole::join;
        }
        this->globalData.m_shellMapOn = FALSE;
        this->globalData.m_playIntro = FALSE;
        this->globalData.m_playSizzle = FALSE;
        // Not a "multi instance" client (as -testMap is): that puts a 127.0.0.x address of its own first in the
        // adapter list, and on Windows it is then the only one, so the lobby would not pick what a player's does.
    }
}

void LanTestCommandLineFlags::parseLanTestName(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.name);
}

void LanTestCommandLineFlags::parseLanTestMap(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.map);
}

void LanTestCommandLineFlags::parseLanTestPlayers(CommandLineArguments& arguments) {
    arguments.readInteger(this->lanTestSettings.players);
}

void LanTestCommandLineFlags::parseLanTestAI(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.ai);
}

void LanTestCommandLineFlags::parseLanTestSlots(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.slots);
}

void LanTestCommandLineFlags::parseLanTestSeed(CommandLineArguments& arguments) {
    arguments.readInteger(this->lanTestSettings.seed);
}

void LanTestCommandLineFlags::parseLanTestFrames(CommandLineArguments& arguments) {
    arguments.readInteger(this->lanTestSettings.frames);
}

void LanTestCommandLineFlags::parseLanTestCRCInterval(CommandLineArguments& arguments) {
    arguments.readInteger(this->lanTestSettings.crcInterval);
}

void LanTestCommandLineFlags::parseLanTestLocalIP(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.localIP);
}

void LanTestCommandLineFlags::parseLanTestJoinIP(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.joinIP);
}

// -lanTestEndBuild <identity> (Common/LanTest.h).
void LanTestCommandLineFlags::parseLanTestEndBuild(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.endBuild);
}

void LanTestCommandLineFlags::parseLanTestTimeout(CommandLineArguments& arguments) {
    arguments.readInteger(this->lanTestSettings.timeoutSeconds);
}

void LanTestCommandLineFlags::parseLanTestCount(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.count);
}

void LanTestCommandLineFlags::parseLanTestBot(CommandLineArguments& arguments) {
    this->lanTestSettings.bot = TRUE;
}

void LanTestCommandLineFlags::parseLanTestQuit(CommandLineArguments& arguments) {
    this->lanTestSettings.quitWhenDone = TRUE;
}

// -lanTestSignIn <stored|telegram|apple|google>: the END bot host signs in to the
// relay as an account (Common/LanTest.h).
void LanTestCommandLineFlags::parseLanTestSignIn(CommandLineArguments& arguments) {
    arguments.readText(this->lanTestSettings.signIn);
}

// -lanTestSurrender: the player surrenders after its last frame (Common/LanTest.h).
void LanTestCommandLineFlags::parseLanTestSurrender(CommandLineArguments& arguments) {
    this->lanTestSettings.surrender = TRUE;
}

// -botRoom <1v1|2v2|ffa>-<easy|medium|hard>: an END bot pool room, a dedicated
// headless host signed in with its stored token that waits for one person for ever and plays to the end
// (Common/BotRoomConfiguration.h, Common/LanTest.h). Options after it still change its settings.
void LanTestCommandLineFlags::parseBotRoom(CommandLineArguments& arguments) {
    const std::optional<std::string_view> botRoom = arguments.next();
    if (!botRoom.has_value()) {
        return;
    }
    LanTestSettings& settings = this->lanTestSettings;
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
