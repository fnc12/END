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

#include "Common/CampaignTest.h"
#include "Common/CommandLineArguments.h"
#include "Common/GlobalData.h"
#include "GameClient/ClientInstance.h"

#include <array>

// -campaignTest: a campaign's missions one after another (Common/CampaignTest.h).
void parseCampaignTest(CommandLineArguments& arguments) {
    if (arguments.readText(TheCampaignTest.settings.campaign)) {
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
    }
}

void parseCampaignTestMission(CommandLineArguments& arguments) {
    arguments.readInteger(TheCampaignTest.settings.firstMission);
}

void parseCampaignTestMissions(CommandLineArguments& arguments) {
    arguments.readInteger(TheCampaignTest.settings.missions);
}

void parseCampaignTestFrames(CommandLineArguments& arguments) {
    arguments.readInteger(TheCampaignTest.settings.frames);
}

void parseCampaignTestSeed(CommandLineArguments& arguments) {
    arguments.readInteger(TheCampaignTest.settings.seed);
}

void parseCampaignTestDifficulty(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> difficulty = arguments.next()) {
        if (*difficulty == "easy") {
            TheCampaignTest.settings.difficulty = DIFFICULTY_EASY;
        } else if (*difficulty == "hard") {
            TheCampaignTest.settings.difficulty = DIFFICULTY_HARD;
        } else {
            TheCampaignTest.settings.difficulty = DIFFICULTY_NORMAL;
        }
    }
}

void parseCampaignTestQuit(CommandLineArguments& arguments) {
    TheCampaignTest.settings.quitWhenDone = TRUE;
}

static const auto campaignTestParameters = std::to_array<CommandLineParam>({
    // A campaign's missions in one process, for tests (Common/CampaignTest.h)
    {"-campaignTest", parseCampaignTest},
    {"-campaignTestMission", parseCampaignTestMission},
    {"-campaignTestMissions", parseCampaignTestMissions},
    {"-campaignTestFrames", parseCampaignTestFrames},
    {"-campaignTestSeed", parseCampaignTestSeed},
    {"-campaignTestDifficulty", parseCampaignTestDifficulty},
    {"-campaignTestQuit", parseCampaignTestQuit},
});

std::span<const CommandLineParam> campaignTestParametersForStartup() {
    return campaignTestParameters;
}
