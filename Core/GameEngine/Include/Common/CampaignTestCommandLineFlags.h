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
struct CampaignTestSettings;

// The -campaignTest flags (Common/CampaignTest.h), parsed at startup: they fill the campaign test's settings, and a
// campaign test skips the shell map and the intro.
class CampaignTestCommandLineFlags : public CommandLineFlags {
  public:
    CampaignTestCommandLineFlags(CampaignTestSettings& campaignTestSettings, GlobalData& globalData);

    bool parse(std::string_view flag, CommandLineArguments& arguments) override;

  private:
    void parseCampaignTest(CommandLineArguments& arguments);
    void parseCampaignTestMission(CommandLineArguments& arguments);
    void parseCampaignTestMissions(CommandLineArguments& arguments);
    void parseCampaignTestFrames(CommandLineArguments& arguments);
    void parseCampaignTestSeed(CommandLineArguments& arguments);
    void parseCampaignTestDifficulty(CommandLineArguments& arguments);
    void parseCampaignTestQuit(CommandLineArguments& arguments);

    CampaignTestSettings& campaignTestSettings;
    GlobalData& globalData;
};
