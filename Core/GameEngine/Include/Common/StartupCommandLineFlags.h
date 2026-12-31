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

// The flags parsed at startup, before the window is made (CommandLine::parseCommandLineForStartup): EA's -win,
// -fullscreen and the ones of TheSuperHackers and END (-headless, -replay, -jobs, -setCwd, -assetPath, -listMaps ...).
// They fill GlobalData or tell the subsystem they are for (the update check, the relay server, the frame logs).
class StartupCommandLineFlags : public CommandLineFlags {
  public:
    explicit StartupCommandLineFlags(GlobalData& globalData);

    bool parse(std::string_view flag, CommandLineArguments& arguments) override;

  private:
    void parseLooseWins(CommandLineArguments& arguments);
    void parseOnlineServer(CommandLineArguments& arguments);
    void parseNoUpdateCheck(CommandLineArguments& arguments);
    void parseUpdateCheckUrl(CommandLineArguments& arguments);
    void parseUpdateCheckDevBuild(CommandLineArguments& arguments);
    void parseWin(CommandLineArguments& arguments);
    void parseNoWin(CommandLineArguments& arguments);
    void parseHeadless(CommandLineArguments& arguments);
    void parseHeadlessFullData(CommandLineArguments& arguments);
    void parseReplay(CommandLineArguments& arguments);
    void parseReplaySaveFrame(CommandLineArguments& arguments);
    void parseLogicProfile(CommandLineArguments& arguments);
#if RTS_ZEROHOUR
    void parseReplayTrace(CommandLineArguments& arguments);
    void parseReplayTraceMoney(CommandLineArguments& arguments);
    void parseReplayTracePositions(CommandLineArguments& arguments);
    void parseReplayTraceTerrain(CommandLineArguments& arguments);
    void parseReplayTraceAll(CommandLineArguments& arguments);
#endif
    void parseJobs(CommandLineArguments& arguments);
    void parseSetCwd(CommandLineArguments& arguments);
    void parseUseCwd(CommandLineArguments& arguments);
    void parseAssetPath(CommandLineArguments& arguments);
#if RTS_ZEROHOUR
    void parseGeneralsAssetPath(CommandLineArguments& arguments);
#endif
    void parseUserDataDirectory(CommandLineArguments& arguments);
    void parseShellClicks(CommandLineArguments& arguments);
    void parseFrameHitchLog(CommandLineArguments& arguments);
    void parseLanNamesCheck(CommandLineArguments& arguments);
    void parseListMaps(CommandLineArguments& arguments);
    void parseListMapsIdentitySearch(CommandLineArguments& arguments);

    GlobalData& globalData;
};

// Shared by -noaudio, -headless and GENERALSX_NO_AUDIO.
void turnAudioOff(GlobalData& globalData);
