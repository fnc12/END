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

#include "Common/CampaignTestCommandLineFlags.h"

#include "Common/CampaignTestSettings.h"
#include "Common/CommandLineArguments.h"
#include "Common/CommandLineFlagName.h"
#include "Common/CommandLineMemberFlag.h"
#include "Common/GameCommon.h"
#include "Common/GlobalData.h"
#include "GameClient/ClientInstance.h"

#include <array>

CampaignTestCommandLineFlags::CampaignTestCommandLineFlags(CampaignTestSettings& campaignTestSettings,
                                                           GlobalData& globalData) :
    campaignTestSettings(campaignTestSettings), globalData(globalData) {}

bool CampaignTestCommandLineFlags::parse(std::string_view flag, CommandLineArguments& arguments) {
    static constexpr auto flags = std::to_array<CommandLineMemberFlag<CampaignTestCommandLineFlags>>({
        // A campaign's missions in one process, for tests (Common/CampaignTest.h)
        {"-campaignTest", &CampaignTestCommandLineFlags::parseCampaignTest},
        {"-campaignTestMission", &CampaignTestCommandLineFlags::parseCampaignTestMission},
        {"-campaignTestMissions", &CampaignTestCommandLineFlags::parseCampaignTestMissions},
        {"-campaignTestFrames", &CampaignTestCommandLineFlags::parseCampaignTestFrames},
        {"-campaignTestSeed", &CampaignTestCommandLineFlags::parseCampaignTestSeed},
        {"-campaignTestDifficulty", &CampaignTestCommandLineFlags::parseCampaignTestDifficulty},
        {"-campaignTestQuit", &CampaignTestCommandLineFlags::parseCampaignTestQuit},
    });
    for (const CommandLineMemberFlag<CampaignTestCommandLineFlags>& memberFlag: flags) {
        if (CommandLineFlagName::matches(flag, memberFlag.name)) {
            (this->*memberFlag.handler)(arguments);
            return true;
        }
    }
    return false;
}

// -campaignTest: a campaign's missions one after another (Common/CampaignTest.h).
void CampaignTestCommandLineFlags::parseCampaignTest(CommandLineArguments& arguments) {
    if (arguments.readText(this->campaignTestSettings.campaign)) {
        this->globalData.m_shellMapOn = FALSE;
        this->globalData.m_playIntro = FALSE;
        this->globalData.m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
    }
}

void CampaignTestCommandLineFlags::parseCampaignTestMission(CommandLineArguments& arguments) {
    arguments.readInteger(this->campaignTestSettings.firstMission);
}

void CampaignTestCommandLineFlags::parseCampaignTestMissions(CommandLineArguments& arguments) {
    arguments.readInteger(this->campaignTestSettings.missions);
}

void CampaignTestCommandLineFlags::parseCampaignTestFrames(CommandLineArguments& arguments) {
    arguments.readInteger(this->campaignTestSettings.frames);
}

void CampaignTestCommandLineFlags::parseCampaignTestSeed(CommandLineArguments& arguments) {
    arguments.readInteger(this->campaignTestSettings.seed);
}

void CampaignTestCommandLineFlags::parseCampaignTestDifficulty(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> difficulty = arguments.next()) {
        if (*difficulty == "easy") {
            this->campaignTestSettings.difficulty = DIFFICULTY_EASY;
        } else if (*difficulty == "hard") {
            this->campaignTestSettings.difficulty = DIFFICULTY_HARD;
        } else {
            this->campaignTestSettings.difficulty = DIFFICULTY_NORMAL;
        }
    }
}

void CampaignTestCommandLineFlags::parseCampaignTestQuit(CommandLineArguments& arguments) {
    this->campaignTestSettings.quitWhenDone = TRUE;
}
