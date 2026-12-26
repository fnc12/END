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

#include "Common/CommandLineFlags.h"

#include <string_view>

class GlobalData;
struct LanTestSettings;

// The -lanTest flags (Common/LanTest.h) and -botRoom, parsed at startup: they fill the LAN test's settings, and a
// LAN test skips the shell map and the intro.
class LanTestCommandLineFlags : public CommandLineFlags {
  public:
    LanTestCommandLineFlags(LanTestSettings& lanTestSettings, GlobalData& globalData);

    bool parse(std::string_view flag, CommandLineArguments& arguments) override;

  private:
    void parseLanTest(CommandLineArguments& arguments);
    void parseLanTestName(CommandLineArguments& arguments);
    void parseLanTestMap(CommandLineArguments& arguments);
    void parseLanTestPlayers(CommandLineArguments& arguments);
    void parseLanTestAI(CommandLineArguments& arguments);
    void parseLanTestSlots(CommandLineArguments& arguments);
    void parseLanTestSeed(CommandLineArguments& arguments);
    void parseLanTestFrames(CommandLineArguments& arguments);
    void parseLanTestCRCInterval(CommandLineArguments& arguments);
    void parseLanTestLocalIP(CommandLineArguments& arguments);
    void parseLanTestJoinIP(CommandLineArguments& arguments);
    void parseLanTestEndBuild(CommandLineArguments& arguments);
    void parseLanTestTimeout(CommandLineArguments& arguments);
    void parseLanTestCount(CommandLineArguments& arguments);
    void parseLanTestBot(CommandLineArguments& arguments);
    void parseLanTestQuit(CommandLineArguments& arguments);
    void parseLanTestSignIn(CommandLineArguments& arguments);
    void parseLanTestSurrender(CommandLineArguments& arguments);
    void parseBotRoom(CommandLineArguments& arguments);

    LanTestSettings& lanTestSettings;
    GlobalData& globalData;
};
