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

#include "Common/StartupCommandLineFlags.h"

#include "Common/CommandLineArguments.h"
#include "Common/CommandLineFlagName.h"
#include "Common/CommandLineMemberFlag.h"
#include "Common/FrameHitchLog.h"
#include "Common/GlobalData.h"
#include "Common/LogicFrameProfiler.h"
#include "Common/MapListReport.h"
#include "Common/ReplaySimulation.h"
#include "Common/UpdateCheck.h"
#include "Common/WorkingDirectory.h"
#include "GameClient/ClientInstance.h"
#include "GameNetwork/OnlineRelay.h"

#include <array>
#include <cstdlib>
#include <format>
#include <iostream>
#include <optional>
#include <string_view>

StartupCommandLineFlags::StartupCommandLineFlags(GlobalData& globalData) : globalData(globalData) {}

bool StartupCommandLineFlags::parse(std::string_view flag, CommandLineArguments& arguments) {
    // Initial Params are parsed before Windows Creation.
    // Note that except for TheGlobalData, no other global objects exist yet when these are parsed.
    // std::array instead of a C array (std::to_array counts the entries).
    static constexpr auto flags = std::to_array<CommandLineMemberFlag<StartupCommandLineFlags>>({
        // Force loose files on disk to override mod archives (#397)
        {"-looseWins", &StartupCommandLineFlags::parseLooseWins},
        // The END relay server (GameNetwork/OnlineRelay.h)
        {"-onlineServer", &StartupCommandLineFlags::parseOnlineServer},
        // The update check (Common/UpdateCheck.h)
        {"-noUpdateCheck", &StartupCommandLineFlags::parseNoUpdateCheck},
        {"-updateCheckUrl", &StartupCommandLineFlags::parseUpdateCheckUrl},
        {"-updateCheckDevBuild", &StartupCommandLineFlags::parseUpdateCheckDevBuild},

        {"-win", &StartupCommandLineFlags::parseWin},
        {"-fullscreen", &StartupCommandLineFlags::parseNoWin},

        // TheSuperHackers @feature helmutbuhler 11/04/2025
        // This runs the game without a window, graphics, input and audio. You can combine this with -replay
        {"-headless", &StartupCommandLineFlags::parseHeadless},
        {"-headlessFullData", &StartupCommandLineFlags::parseHeadlessFullData},

        // TheSuperHackers @feature helmutbuhler 13/04/2025
        // Play back a replay. Pass the filename including .rep afterwards.
        // You can pass this multiple times to play back multiple replays.
        // You can also include wildcards. The file must be in the replay folder or in a subfolder.
        {"-replay", &StartupCommandLineFlags::parseReplay},
        {"-replaySaveFrame", &StartupCommandLineFlags::parseReplaySaveFrame},
        // Time every logic frame and print the slow ones (Common/LogicFrameProfiler.h).
        {"-logicProfile", &StartupCommandLineFlags::parseLogicProfile},
#if RTS_ZEROHOUR
        // Write what happens in the replay to a text file (GameLogic/ReplayTrace.h).
        {"-replayTrace", &StartupCommandLineFlags::parseReplayTrace},
        {"-replayTraceMoney", &StartupCommandLineFlags::parseReplayTraceMoney},
        {"-replayTracePositions", &StartupCommandLineFlags::parseReplayTracePositions},
        {"-replayTraceTerrain", &StartupCommandLineFlags::parseReplayTraceTerrain},
        {"-replayTraceAll", &StartupCommandLineFlags::parseReplayTraceAll},
#endif

        // TheSuperHackers @feature helmutbuhler 23/05/2025
        // Simulate each replay in a separate process and use 1..N processes at the same time.
        // (If you have 4 cores, call it with -jobs 4)
        // If you do not call this, all replays will be simulated in sequence in the same process.
        {"-jobs", &StartupCommandLineFlags::parseJobs},

        // TheSuperHackers @feature CryoTheRenegade 14/08/2026
        // Use the current working directory as provided by the OS, or an explicit path.
        // The last successful selection wins; otherwise use the executable directory.
        {"-setCwd", &StartupCommandLineFlags::parseSetCwd},
        {"-useCwd", &StartupCommandLineFlags::parseUseCwd},

        // Support -assetPath and -generalsAssetPath for launcher workspaces
        {"-assetPath", &StartupCommandLineFlags::parseAssetPath},
#if RTS_ZEROHOUR
        {"-generalsAssetPath", &StartupCommandLineFlags::parseGeneralsAssetPath},
#endif
        // The user data folder (the endrts:// command passes it: MapLinkStartCommand).
        {"-userDataDir", &StartupCommandLineFlags::parseUserDataDirectory},

        {"-shellClicks", &StartupCommandLineFlags::parseShellClicks},
        {"-frameHitchLog", &StartupCommandLineFlags::parseFrameHitchLog},

        {"-lanNamesCheck", &StartupCommandLineFlags::parseLanNamesCheck},
        // The map dialog's lists, printed (Common/MapListReport.h)
        {"-listMaps", &StartupCommandLineFlags::parseListMaps},
        {"-listMapsIdentitySearch", &StartupCommandLineFlags::parseListMapsIdentitySearch},
    });
    for (const CommandLineMemberFlag<StartupCommandLineFlags>& memberFlag: flags) {
        if (CommandLineFlagName::matches(flag, memberFlag.name)) {
            (this->*memberFlag.handler)(arguments);
            return true;
        }
    }
    return false;
}

//=============================================================================
//=============================================================================
void StartupCommandLineFlags::parseWin(CommandLineArguments& arguments) {
    this->globalData.m_windowed = true;
}

// Shared by -noaudio, -headless and GENERALSX_NO_AUDIO.
void turnAudioOff(GlobalData& globalData) {
    globalData.m_audioOn = false;
    globalData.m_speechOn = false;
    globalData.m_soundsOn = false;
    globalData.m_musicOn = false;
}

//=============================================================================
//=============================================================================
void StartupCommandLineFlags::parseNoWin(CommandLineArguments& arguments) {
    this->globalData.m_windowed = false;
}

void StartupCommandLineFlags::parseHeadless(CommandLineArguments& arguments) {
    this->globalData.m_headless = TRUE;
    this->globalData.m_playIntro = FALSE;
    this->globalData.m_playSizzle = FALSE;
    // Headless means no audio, as documented below. GameData.ini sets AudioOn
    // again, so parseCommandLineForEngineInit applies this once more after it is loaded.
    turnAudioOff(this->globalData);

    // TheSuperHackers @fix bobtista 03/02/2026 Set DX8Wrapper_IsWindowed to false in headless
    // mode so that ignoringAsserts() works correctly throughout the entire process lifetime,
    // including during shutdown after TheGlobalData has been destroyed.
    extern bool DX8Wrapper_IsWindowed;
    DX8Wrapper_IsWindowed = false;
}

// Headless, but with the data only drawing uses loaded (GlobalData::isHeadlessSlim).
void StartupCommandLineFlags::parseHeadlessFullData(CommandLineArguments& arguments) {
    this->globalData.m_headlessFullData = TRUE;
}

void StartupCommandLineFlags::parseReplay(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> replay = arguments.next()) {
        this->globalData.m_simulateReplays.push_back(AsciiString(replay->data(), static_cast<int>(replay->size())));

        this->globalData.m_playIntro = FALSE;
        this->globalData.m_playSizzle = FALSE;
        this->globalData.m_shellMapOn = FALSE;

        // Make replay playback possible while other clients (possible retail) are running
        rts::ClientInstance::setMultiInstance(TRUE);
        rts::ClientInstance::skipPrimaryInstance();
    }
}

void StartupCommandLineFlags::parseJobs(CommandLineArguments& arguments) {
    if (arguments.readInteger(this->globalData.m_simulateReplayJobs)) {
        if (this->globalData.m_simulateReplayJobs < SIMULATE_REPLAYS_SEQUENTIAL ||
            this->globalData.m_simulateReplayJobs == 0) {
            std::cout << std::format("Invalid number of jobs: {}\n", this->globalData.m_simulateReplayJobs);
            exit(1);
        }
    }
}

void StartupCommandLineFlags::parseUseCwd(CommandLineArguments& arguments) {
    // -useCwd restores the startup working directory.
    rts::WorkingDirectory::setStartupWorkingDirectory();
}

void StartupCommandLineFlags::parseSetCwd(CommandLineArguments& arguments) {
    // -setCwd <path> overrides the working directory.
    if (const std::optional<std::string_view> path = arguments.next()) {
        rts::WorkingDirectory::setCustomWorkingDirectory(*path);
    }
}

// Support -assetPath and -generalsAssetPath for launcher workspaces
void StartupCommandLineFlags::parseAssetPath(CommandLineArguments& arguments) {
    arguments.readText(this->globalData.m_assetPath);
}

#if RTS_ZEROHOUR
void StartupCommandLineFlags::parseGeneralsAssetPath(CommandLineArguments& arguments) {
    arguments.readText(this->globalData.m_generalsAssetPath);
}
#endif

// -userDataDir <folder>: the user data folder (Options.ini, maps, saves, replays),
// as GENERALSX_USER_DATA_DIR. The folder is applied before GlobalData makes its path (exportLauncherFolderArguments);
// here it is only consumed.
void StartupCommandLineFlags::parseUserDataDirectory(CommandLineArguments& arguments) {
    arguments.next();
}

// Allow loose files on disk to override mod archives (#397)
void StartupCommandLineFlags::parseLooseWins(CommandLineArguments& arguments) {
    this->globalData.m_looseFilesWin = TRUE;
}

// -replaySaveFrame <frame> (Common/ReplaySimulation.h)
void StartupCommandLineFlags::parseReplaySaveFrame(CommandLineArguments& arguments) {
    if (const std::optional<Int> frame = arguments.nextInteger()) {
        ReplaySimulation::setSaveFrame(static_cast<UnsignedInt>(*frame));
    }
}

#if RTS_ZEROHOUR
// -replayTrace <file> and its options (GameLogic/ReplayTrace.h).
void StartupCommandLineFlags::parseReplayTrace(CommandLineArguments& arguments) {
    arguments.readText(this->globalData.m_replayTraceOptions.file);
}

void StartupCommandLineFlags::parseReplayTraceMoney(CommandLineArguments& arguments) {
    if (const std::optional<Int> frames = arguments.nextInteger()) {
        this->globalData.m_replayTraceOptions.moneyFrames = static_cast<UnsignedInt>(*frames);
    }
}

void StartupCommandLineFlags::parseReplayTracePositions(CommandLineArguments& arguments) {
    if (const std::optional<Int> frames = arguments.nextInteger()) {
        this->globalData.m_replayTraceOptions.positionFrames = static_cast<UnsignedInt>(*frames);
    }
}

void StartupCommandLineFlags::parseReplayTraceTerrain(CommandLineArguments& arguments) {
    arguments.readInteger(this->globalData.m_replayTraceOptions.terrainCellSize);
}

void StartupCommandLineFlags::parseReplayTraceAll(CommandLineArguments& arguments) {
    this->globalData.m_replayTraceOptions.allObjects = true;
}
#endif

// -logicProfile <milliseconds>: print logic frames slower than that, with what they
// were spent on, and a summary at the end (Common/LogicFrameProfiler.h).
void StartupCommandLineFlags::parseLogicProfile(CommandLineArguments& arguments) {
    if (arguments.nextStartsWithDigit()) {
        if (const std::optional<double> milliseconds = arguments.nextDouble()) {
            TheLogicFrameProfiler.start(*milliseconds);
            return;
        }
    }
    TheLogicFrameProfiler.start(16.0);  // no number: 16 ms, one frame at 60 fps
}

// -onlineServer <url>: the END relay server of the Online button
// (GameNetwork/OnlineRelay.h), e.g. ws://127.0.0.1:8790/relay for a test server.
void StartupCommandLineFlags::parseOnlineServer(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> url = arguments.next()) {
        TheOnlineRelay.setServerOverride(*url);
    }
}

// The main menu's check for a newer END (Common/UpdateCheck.h): -noUpdateCheck
// switches it off (the test scripts pass it), -updateCheckUrl <url> reads another latest.json (a file:// path is read
// from the disk, nothing goes to the network: the UI check), -updateCheckDevBuild checks in a build with uncommitted
// changes or a debug build too.
void StartupCommandLineFlags::parseNoUpdateCheck(CommandLineArguments& arguments) {
    TheUpdateCheck.disable();
}

void StartupCommandLineFlags::parseUpdateCheckUrl(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> url = arguments.next()) {
        TheUpdateCheck.setSourceOverride(*url);
    }
}

void StartupCommandLineFlags::parseUpdateCheckDevBuild(CommandLineArguments& arguments) {
    TheUpdateCheck.allowDevelopmentBuild();
}

// -shellClicks "<window>,<seconds>;..." (GameClient/ShellClicks.h)
void StartupCommandLineFlags::parseShellClicks(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> clicks = arguments.next()) {
        this->globalData.m_commandLineData.shellClicks = *clicks;
        // A scripted run: no update check unless -updateCheckUrl names one.
        TheUpdateCheck.markScriptedRun();
    }
}

// -frameHitchLog [milliseconds]: write every frame longer than that (default 50)
// to FrameHitches.log in the user data folder (Common/FrameHitchLog.h).
void StartupCommandLineFlags::parseFrameHitchLog(CommandLineArguments& arguments) {
    if (arguments.nextStartsWithDigit()) {
        if (const std::optional<Int> milliseconds = arguments.nextInteger()) {
            TheFrameHitchLog.setCommandLineThreshold(static_cast<std::uint32_t>(*milliseconds));
            return;
        }
    }
    TheFrameHitchLog.setCommandLineThreshold(50);
}

// -lanNamesCheck: 8 long Cyrillic names through the game options (Common/LanNamesCheck.h).
// -listMaps: print the map dialog's lists and exit (Common/MapListReport.h). Headless
// and a second instance: it may run while the player's game runs and leaves it alone.
void StartupCommandLineFlags::parseListMaps(CommandLineArguments& arguments) {
    MapListReport::request();
    this->parseHeadless(arguments);
    this->globalData.m_shellMapOn = FALSE;
    rts::ClientInstance::setMultiInstance(TRUE);
    rts::ClientInstance::skipPrimaryInstance();
}

// -listMapsIdentitySearch: -listMaps and the search of a map by an identity no map has, twice (Common/MapListReport.h).
void StartupCommandLineFlags::parseListMapsIdentitySearch(CommandLineArguments& arguments) {
    this->parseListMaps(arguments);
    this->globalData.m_commandLineData.listMapsIdentitySearch = true;
}

void StartupCommandLineFlags::parseLanNamesCheck(CommandLineArguments& arguments) {
    this->globalData.m_commandLineData.lanNamesCheck = true;
    this->globalData.m_shellMapOn = FALSE;
    this->globalData.m_playIntro = FALSE;
    this->globalData.m_playSizzle = FALSE;
}
