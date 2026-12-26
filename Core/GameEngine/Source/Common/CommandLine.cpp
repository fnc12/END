/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#ifndef _WIN32
#include "file_compat.h"
#define _S_IFDIR S_IFDIR
#endif

#include "Common/ArchiveFileSystem.h"
#include "Common/CampaignTest.h"
#include "GameClient/ShellClicks.h"
#include "Common/CommandLine.h"
#include "Common/CommandLineArguments.h"
#include "Common/CRCDebug.h"
#include "Common/FrameHitchLog.h"
#include "Common/LocalFileSystem.h"
#include "Common/ReplaySimulation.h"
#include "Common/LanNamesCheck.h"
#include "Common/MapListReport.h"
#include "Common/BotRoomConfiguration.h"
#include "Common/LanTest.h"
#include "Common/UpdateCheck.h"
#include "GameNetwork/OnlineRelay.h"
#include "Common/version.h"
#include "Common/WorkingDirectory.h"
#include "GameClient/ClientInstance.h"
#include "GameClient/TerrainVisual.h"  // for TERRAIN_LOD_MIN definition
#include "GameClient/GameText.h"
#include "GameNetwork/NetworkDefs.h"

#include "Common/LogicFrameProfiler.h"

#include <array>
#include <cstdlib>
#include <format>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>

Bool TheDebugIgnoreSyncErrors = FALSE;
Bool TheDebugIgnoreReplaySyncErrors = FALSE;
extern Int DX8Wrapper_PreserveFPU;

#ifdef DEBUG_CRC
Int TheCRCFirstFrameToLog = -1;
UnsignedInt TheCRCLastFrameToLog = 0xffffffff;
Bool g_keepCRCSaves = FALSE;
Bool g_saveDebugCRCPerFrame = FALSE;
AsciiString g_saveDebugCRCPerFrameDir;
Bool g_crcModuleDataFromLogic = FALSE;
Bool g_crcModuleDataFromClient = FALSE;
Bool g_verifyClientCRC = FALSE;  // verify that GameLogic CRC doesn't change from client
Bool g_clientDeepCRC = FALSE;
Bool g_logObjectCRCs = FALSE;
#endif

#if defined(RTS_DEBUG)
extern Bool g_useStringFile;
#endif

// A handler reads the arguments after its flag (CommandLineArguments): what it read is what the flag consumed.
// A named alias without abbreviations.
using ParameterParser = void (*)(CommandLineArguments& arguments);

// A constexpr constant.
constexpr UnsignedByte F_NOCASE = 1;  // Case-insensitive

struct CommandLineParam {
    // A std::string_view, not a char pointer (each is a string literal).
    std::string_view name;
    // No abbreviation: parser, not func.
    ParameterParser parser;
};

// actualPath, not actualpath.
static void ConvertShortMapPathToLongMapPath(AsciiString& mapName) {
    AsciiString path = mapName;
    AsciiString token;
    AsciiString actualPath;

    if (getFirstPathSeparator(path.str()) == nullptr) {
        DEBUG_CRASH(("Invalid map name %s", mapName.str()));
        return;
    }
    path.nextToken(&token, "\\/");
    while (!token.endsWithNoCase(".map") && (!token.isEmpty())) {
        actualPath.concat(token);
        actualPath.concat('\\');
        path.nextToken(&token, "\\/");
    }

    if (!token.endsWithNoCase(".map")) {
        DEBUG_CRASH(("Invalid map name %s", mapName.str()));
        return;
    }
    // remove the .map from the end.
    token.truncateBy(4);

    actualPath.concat(token);
    actualPath.concat('\\');
    actualPath.concat(token);
    actualPath.concat(".map");

    mapName = actualPath;
}

//=============================================================================
//=============================================================================
void parseNoLogOrCrash(CommandLineArguments& arguments) {
    DEBUG_CRASH(("-NoLogOrCrash not supported in this build"));
}

//=============================================================================
//=============================================================================
void parseWin(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_windowed = true;
}

//=============================================================================
//=============================================================================
void parseNoMusic(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_musicOn = false;
}

//=============================================================================
//=============================================================================
void parseNoVideo(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_videoOn = false;
}

//=============================================================================
//=============================================================================
void parseFPUPreserve(CommandLineArguments& arguments) {
    arguments.readInteger(DX8Wrapper_PreserveFPU);
}

//=============================================================================
//=============================================================================
void parseUseWaveEditor(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_usingWaterTrackEditor = TRUE;
}

//=============================================================================
//=============================================================================
void parseFullViewport(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_viewportHeightScale = 1.0f;
}

#if defined(RTS_DEBUG)

//=============================================================================
//=============================================================================
void parseUseCSF(CommandLineArguments& arguments) {
    g_useStringFile = FALSE;
}

//=============================================================================
//=============================================================================
void parseNoInputDisable(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_disableScriptedInputDisabling = true;
}

//=============================================================================
//=============================================================================
void parseNoFade(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_disableCameraFade = true;
}

//=============================================================================
//=============================================================================
void parseNoMilCap(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_disableMilitaryCaption = true;
}
#endif  // RTS_DEBUG

//=============================================================================
//=============================================================================
void parseDebugCRCFromFrame(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    arguments.readInteger(TheCRCFirstFrameToLog);
#endif
}

//=============================================================================
//=============================================================================
void parseDebugCRCUntilFrame(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    if (const std::optional<Int> frame = arguments.nextInteger()) {
        TheCRCLastFrameToLog = *frame;
    }
#endif
}

//=============================================================================
//=============================================================================
void parseKeepCRCSave(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    g_keepCRCSaves = TRUE;
#endif
}

//=============================================================================
//=============================================================================
void parseSaveDebugCRCPerFrame(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    if (arguments.readText(g_saveDebugCRCPerFrameDir)) {
        g_saveDebugCRCPerFrame = TRUE;
        if (TheCRCFirstFrameToLog == -1) {
            TheCRCFirstFrameToLog = 0;
        }
    }
#endif
}

//=============================================================================
//=============================================================================
void parseCRCLogicModuleData(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    g_crcModuleDataFromLogic = TRUE;
#endif
}

//=============================================================================
//=============================================================================
void parseCRCClientModuleData(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    g_crcModuleDataFromClient = TRUE;
#endif
}

//=============================================================================
//=============================================================================
void parseClientDeepCRC(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    g_clientDeepCRC = TRUE;
#endif
}

//=============================================================================
//=============================================================================
void parseVerifyClientCRC(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    g_verifyClientCRC = TRUE;
#endif
}

//=============================================================================
//=============================================================================
void parseLogObjectCRCs(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    g_logObjectCRCs = TRUE;
#endif
}

//=============================================================================
//=============================================================================
void parseNetCRCInterval(CommandLineArguments& arguments) {
#if defined(DEBUG_CRC) && !RETAIL_COMPATIBLE_NETWORKING
    arguments.readInteger(NET_CRC_INTERVAL);
#endif
}

//=============================================================================
//=============================================================================
void parseReplayCRCInterval(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    arguments.readInteger(REPLAY_CRC_INTERVAL);
#endif
}

//=============================================================================
//=============================================================================
void parseNoDraw(CommandLineArguments& arguments) {
#ifdef DEBUG_CRC
    TheWritableGlobalData->m_noDraw = TRUE;
#endif
}

#if defined(RTS_DEBUG)

//=============================================================================
//=============================================================================
void parseLogToConsole(CommandLineArguments& arguments) {
#ifdef ALLOW_DEBUG_UTILS
    DebugSetFlags(DebugGetFlags() | DEBUG_FLAG_LOG_TO_CONSOLE);
#endif
}

#endif  // RTS_DEBUG

//=============================================================================
//=============================================================================
// Shared by -noaudio, -headless and GENERALSX_NO_AUDIO.
static void turnAudioOff() {
    TheWritableGlobalData->m_audioOn = false;
    TheWritableGlobalData->m_speechOn = false;
    TheWritableGlobalData->m_soundsOn = false;
    TheWritableGlobalData->m_musicOn = false;
}

void parseNoAudio(CommandLineArguments& arguments) {
    turnAudioOff();
}

//=============================================================================
//=============================================================================
void parseNoWin(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_windowed = false;
}

void parseFullVersion(CommandLineArguments& arguments) {
    // The value is looked at, not consumed (as EA's parser did).
    if (TheVersion && arguments.remaining() > 0) {
        if (const std::optional<Int> showFullVersion = arguments.peekInteger()) {
            TheVersion->setShowFullVersion(*showFullVersion != 0);
        }
    }
}

void parseNoShadows(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_useShadowVolumes = false;
    TheWritableGlobalData->m_useShadowDecals = false;
}

void parseMapName(CommandLineArguments& arguments) {
    // Only as the last argument, and the map is looked at, not consumed (as EA's parser did).
    if (arguments.remaining() == 1) {
        const std::string_view mapName = *arguments.peek();
        TheWritableGlobalData->m_mapName.set(mapName.data(), static_cast<int>(mapName.size()));
        ConvertShortMapPathToLongMapPath(TheWritableGlobalData->m_mapName);
    }
}

void parseHeadless(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_headless = TRUE;
    TheWritableGlobalData->m_playIntro = FALSE;
    TheWritableGlobalData->m_playSizzle = FALSE;
    // Headless means no audio, as documented below. GameData.ini sets AudioOn
    // again, so parseCommandLineForEngineInit applies this once more after it is loaded.
    turnAudioOff();

    // TheSuperHackers @fix bobtista 03/02/2026 Set DX8Wrapper_IsWindowed to false in headless
    // mode so that ignoringAsserts() works correctly throughout the entire process lifetime,
    // including during shutdown after TheGlobalData has been destroyed.
    extern bool DX8Wrapper_IsWindowed;
    DX8Wrapper_IsWindowed = false;
}

// Headless, but with the data only drawing uses loaded (GlobalData::isHeadlessSlim).
void parseHeadlessFullData(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_headlessFullData = TRUE;
}

void parseReplay(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> replay = arguments.next()) {
        TheWritableGlobalData->m_simulateReplays.push_back(
            AsciiString(replay->data(), static_cast<int>(replay->size())));

        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        TheWritableGlobalData->m_shellMapOn = FALSE;

        // Make replay playback possible while other clients (possible retail) are running
        rts::ClientInstance::setMultiInstance(TRUE);
        rts::ClientInstance::skipPrimaryInstance();
    }
}

void parseJobs(CommandLineArguments& arguments) {
    if (arguments.readInteger(TheWritableGlobalData->m_simulateReplayJobs)) {
        if (TheGlobalData->m_simulateReplayJobs < SIMULATE_REPLAYS_SEQUENTIAL ||
            TheGlobalData->m_simulateReplayJobs == 0) {
            printf("Invalid number of jobs: %d\n", TheGlobalData->m_simulateReplayJobs);
            exit(1);
        }
    }
}

void parseUseCwd(CommandLineArguments& arguments) {
    // -useCwd restores the startup working directory.
    rts::WorkingDirectory::setStartupWorkingDirectory();
}

void parseSetCwd(CommandLineArguments& arguments) {
    // -setCwd <path> overrides the working directory.
    if (const std::optional<std::string_view> path = arguments.next()) {
        rts::WorkingDirectory::setCustomWorkingDirectory(*path);
    }
}

// Support -assetPath and -generalsAssetPath for launcher workspaces
void parseAssetPath(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_assetPath);
}

#if RTS_ZEROHOUR
void parseGeneralsAssetPath(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_generalsAssetPath);
}
#endif

// -userDataDir <folder>: the user data folder (Options.ini, maps, saves, replays),
// as GENERALSX_USER_DATA_DIR. The folder is applied before GlobalData makes its path (exportLauncherFolderArguments);
// here it is only consumed.
void parseUserDataDirectory(CommandLineArguments& arguments) {
    arguments.next();
}

// A resolution on the command line is the player's choice
// (m_resolutionSource): the display does not replace it with the desktop's.
void parseXRes(CommandLineArguments& arguments) {
    if (arguments.readInteger(TheWritableGlobalData->m_xResolution)) {
        TheWritableGlobalData->m_resolutionSource = ResolutionSource::CommandLine;
    }
}

void parseYRes(CommandLineArguments& arguments) {
    if (arguments.readInteger(TheWritableGlobalData->m_yResolution)) {
        TheWritableGlobalData->m_resolutionSource = ResolutionSource::CommandLine;
    }
}

#if defined(RTS_DEBUG)
//=============================================================================
//=============================================================================
void parseLatencyAverage(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_latencyAverage);
}

//=============================================================================
//=============================================================================
void parseLatencyAmplitude(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_latencyAmplitude);
}

//=============================================================================
//=============================================================================
void parseLatencyPeriod(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_latencyPeriod);
}

//=============================================================================
//=============================================================================
void parseLatencyNoise(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_latencyNoise);
}

//=============================================================================
//=============================================================================
void parsePacketLoss(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_packetLoss);
}

//=============================================================================
//=============================================================================
void parseLowDetail(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_terrainLOD = TERRAIN_LOD_MIN;
}

//=============================================================================
//=============================================================================
void parseNoDynamicLOD(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_enableDynamicLOD = FALSE;
}

//=============================================================================
//=============================================================================
void parseNoStaticLOD(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_enableStaticLOD = FALSE;
}

//=============================================================================
//=============================================================================
void parseFPSLimit(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_framesPerSecondLimit);
}

//=============================================================================
void parseNoViewLimit(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_useCameraConstraints = FALSE;
}

void parseWireframe(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_wireframe = TRUE;
}

void parseShowCollision(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_showCollisionExtents = TRUE;
}

void parseNoShowClientPhysics(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_showClientPhysics = FALSE;
}

void parseShowTerrainNormals(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_showTerrainNormals = TRUE;
}

void parseStateMachineDebug(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_stateMachineDebug = TRUE;
}

void parseJabber(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_jabberOn = TRUE;
}

void parseMunkee(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_munkeeOn = TRUE;
}
#endif  // defined(RTS_DEBUG)

void parseScriptDebug(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_scriptDebug = TRUE;
    TheWritableGlobalData->m_winCursors = TRUE;
}

void parseParticleEdit(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_particleEdit = TRUE;
    TheWritableGlobalData->m_winCursors = TRUE;
    TheWritableGlobalData->m_windowed = TRUE;
}

void parseBuildMapCache(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_buildMapCache = true;
}

#if defined(RTS_DEBUG) || defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
void parsePreload(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_preloadAssets = TRUE;
}
#endif

#if defined(RTS_DEBUG)
void parseDisplayDebug(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_displayDebug = TRUE;
}

void parseFile(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_initialFile)) {
        ConvertShortMapPathToLongMapPath(TheWritableGlobalData->m_initialFile);
    }
}

void parsePreloadEverything(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_preloadAssets = TRUE;
    TheWritableGlobalData->m_preloadEverything = TRUE;
}

void parseLogAssets(CommandLineArguments& arguments) {
    if (FILE* logFile = fopen("PreloadedAssets.txt", "w")) {  //clear the file
        fclose(logFile);
    }
    TheWritableGlobalData->m_preloadReport = TRUE;
}

/// begin stuff for VTUNE
void parseVTune(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_vTune = TRUE;
}
/// end stuff for VTUNE

#endif  // defined(RTS_DEBUG)

void parseLoadSave(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_loadSaveGame)) {
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
    }
}

void parseLoadReplay(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_loadReplayGame)) {
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
    }
}

void parseIgnoreReplaySyncErrors(CommandLineArguments& arguments) {
    TheDebugIgnoreReplaySyncErrors = true;
}

//=============================================================================
//=============================================================================

void parseNoFX(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_useFX = FALSE;
}

#if defined(RTS_DEBUG) && ENABLE_CONFIGURABLE_SHROUD
void parseNoShroud(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_shroudOn = FALSE;
}
#endif

void parseForceBenchmark(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_forceBenchmark = TRUE;
}

void parseNoMoveCamera(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_disableCameraMovement = true;
}

#if defined(RTS_DEBUG)
void parseNoCinematic(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_disableCameraMovement = true;
    TheWritableGlobalData->m_disableMilitaryCaption = true;
    TheWritableGlobalData->m_disableCameraFade = true;
    TheWritableGlobalData->m_disableScriptedInputDisabling = true;
}
#endif

void parseSync(CommandLineArguments& arguments) {
    TheDebugIgnoreSyncErrors = true;
}

void parseNoShellMap(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_shellMapOn = FALSE;
}

void parseNoShaders(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_chipSetType = 1;  //force to a voodoo card which uses least amount of features.
}

void parseNoLogo(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_playIntro = FALSE;
    TheWritableGlobalData->m_playSizzle = FALSE;
}

void parseShellMap(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_shellMapName);
}

void parseNoWindowAnimation(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_animateWindows = FALSE;
}

void parseWinCursors(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_winCursors = TRUE;
}

void parseQuickStart(CommandLineArguments& arguments) {
    parseNoLogo(arguments);
    parseNoShellMap(arguments);
    parseNoWindowAnimation(arguments);
}

void parseConstantDebug(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_constantDebugUpdate = TRUE;
}

#if defined(RTS_DEBUG)
void parseExtraLogging(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_extraLogging = TRUE;
}
#endif

//-allAdvice feature
/*
Int parseAllAdvice( char *args[], int num )
{
	TheWritableGlobalData->m_allAdvice = TRUE;

	return 1;
}
*/

void parseShowTeamDot(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_showTeamDot = TRUE;
}

#if defined(RTS_DEBUG)
void parseSelectAll(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_allowUnselectableSelection = TRUE;
}

void parseRunAhead(CommandLineArguments& arguments) {
    // Both numbers or none; a single one left is consumed all the same (as EA's parser did).
    if (arguments.remaining() < 2) {
        arguments.next();
        return;
    }
    const std::optional<Int> minimumRunAhead = arguments.nextInteger();
    const std::optional<Int> maximumFramesAhead = arguments.nextInteger();
    if (minimumRunAhead.has_value() && maximumFramesAhead.has_value()) {
        MIN_RUNAHEAD = *minimumRunAhead;
        MAX_FRAMES_AHEAD = *maximumFramesAhead;
        FRAME_DATA_LENGTH = (MAX_FRAMES_AHEAD + 1) * 2;
    }
}
#endif

void parseSeed(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_fixedSeed);
}

void parseIncrAGPBuf(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_incrementalAGPBuf = TRUE;
}

void parseNetMinPlayers(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_netMinPlayers);
}

void parsePlayStats(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_playStats);
}

void parseDemoLoadScreen(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_loadScreenDemo = TRUE;
}

#if defined(RTS_DEBUG)
void parseSaveStats(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_baseStatsDir)) {
        TheWritableGlobalData->m_saveStats = TRUE;
    }
}
#endif

#if defined(RTS_DEBUG)
void parseSaveAllStats(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_baseStatsDir)) {
        TheWritableGlobalData->m_saveStats = TRUE;
        TheWritableGlobalData->m_saveAllStats = TRUE;
    }
}
#endif

#if defined(RTS_DEBUG)
void parseLocalMOTD(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_MOTDPath)) {
        TheWritableGlobalData->m_useLocalMOTD = TRUE;
    }
}
#endif

#if defined(RTS_DEBUG)
void parseCameraDebug(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_debugCamera = TRUE;
}
#endif

#if defined(RTS_DEBUG)
void parseBenchmark(CommandLineArguments& arguments) {
    if (const std::optional<Int> benchmarkTime = arguments.nextInteger()) {
        TheWritableGlobalData->m_benchmarkTimer = *benchmarkTime;
        TheWritableGlobalData->m_playStats = *benchmarkTime;
    }
}
#endif

#if defined(RTS_DEBUG)
#ifdef DUMP_PERF_STATS
void parseStats(CommandLineArguments& arguments) {
    if (arguments.readInteger(TheWritableGlobalData->m_statsInterval)) {
        TheWritableGlobalData->m_dumpStatsAtInterval = TRUE;
    }
}
#endif
#endif

#ifdef DEBUG_CRASHING
void parseIgnoreAsserts(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_debugIgnoreAsserts = true;
}
#endif

#ifdef DEBUG_STACKTRACE
void parseIgnoreStackTrace(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_debugIgnoreStackTrace = true;
}
#endif

void parseNoFPSLimit(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_useFpsLimit = false;
    TheWritableGlobalData->m_framesPerSecondLimit = 30000;
}

void parseDumpAssetUsage(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_dumpAssetUsage = true;
}

void parseJumpToFrame(CommandLineArguments& arguments) {
    if (arguments.remaining() > 0) {
        parseNoFPSLimit(arguments);
        if (const std::optional<Int> frame = arguments.nextInteger()) {
            TheWritableGlobalData->m_noDraw = *frame;
        }
    }
}

void parseUpdateImages(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_shouldUpdateTGAToDDS = TRUE;
}

void parseMod(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> modArgument = arguments.next()) {
        const AsciiString modName(modArgument->data(), static_cast<int>(modArgument->size()));
        AsciiString modPath = modName;
        if (strchr(modPath.str(), ':') || modPath.startsWith("/") || modPath.startsWith("\\")) {
            // full path passed in.  Don't append base path.
        } else {
            modPath.format("%s%s", TheGlobalData->getPath_UserData().str(), modName.str());
        }
        DEBUG_LOG(("Looking for mod '%s'", modPath.str()));

        if (!TheLocalFileSystem->doesFileExist(modPath.str())) {
            DEBUG_LOG(("Mod does not exist."));
            return;  // no such file/dir.
        }

        // now check for dir-ness
        struct _stat statBuf;
        if (_stat(modPath.str(), &statBuf) != 0) {
            DEBUG_LOG(("Could not _stat() mod."));
            return;  // could not stat the file/dir.
        }

        if (statBuf.st_mode & _S_IFDIR) {
            if (!modPath.endsWith("\\") && !modPath.endsWith("/")) {
                modPath.concat('\\');
            }
            DEBUG_LOG(("Mod dir is '%s'.", modPath.str()));
            TheWritableGlobalData->m_modDir = modPath;
        } else {
            DEBUG_LOG(("Mod file is '%s'.", modPath.str()));
            TheWritableGlobalData->m_modBIG = modPath;
        }
    }
}

#ifdef DEBUG_LOGGING
void parseSetDebugLevel(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> levelName = arguments.next()) {
        for (Int level = 0; level < DEBUG_LEVEL_MAX; ++level) {
            if (*levelName == TheDebugLevels[level]) {
                DebugLevelMask |= 1 << level;
                break;
            }
        }
    }
}

void parseClearDebugLevel(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> levelName = arguments.next()) {
        for (Int debugLevel = 0; debugLevel < DEBUG_LEVEL_MAX; ++debugLevel) {
            if (*levelName == TheDebugLevels[debugLevel]) {
                DebugLevelMask &= ~(1 << debugLevel);
                break;
            }
        }
    }
}
#endif

// Allow loose files on disk to override mod archives (#397)
void parseLooseWins(CommandLineArguments& arguments) {
    if (TheWritableGlobalData) {
        TheWritableGlobalData->m_looseFilesWin = TRUE;
    }
}

// -testMap and its options: start a map straight from the
// command line (see Common/TestMap.h). Parsed at startup: a test run may start while the game
// already runs, so it is a second instance.
void parseTestMap(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.map)) {
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
    }
}

void parseTestMapFaction(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.faction);
}

void parseTestMapAI(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.aiCount);
}

void parseTestMapStart(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.startPosition);
}

void parseTestMapColor(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.color);
}

void parseTestMapSeed(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.seed);
}

// -testMapObject <template> (Common/TestMap.h)
void parseTestMapObject(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.reportObject);
}

// -replaySaveFrame <frame> (Common/ReplaySimulation.h)
void parseReplaySaveFrame(CommandLineArguments& arguments) {
    if (const std::optional<Int> frame = arguments.nextInteger()) {
        ReplaySimulation::setSaveFrame(static_cast<UnsignedInt>(*frame));
    }
}

#if RTS_ZEROHOUR
// -replayTrace <file> and its options (GameLogic/ReplayTrace.h).
void parseReplayTrace(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_replayTraceOptions.file);
}

void parseReplayTraceMoney(CommandLineArguments& arguments) {
    if (const std::optional<Int> frames = arguments.nextInteger()) {
        TheWritableGlobalData->m_replayTraceOptions.moneyFrames = static_cast<UnsignedInt>(*frames);
    }
}

void parseReplayTracePositions(CommandLineArguments& arguments) {
    if (const std::optional<Int> frames = arguments.nextInteger()) {
        TheWritableGlobalData->m_replayTraceOptions.positionFrames = static_cast<UnsignedInt>(*frames);
    }
}

void parseReplayTraceTerrain(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_replayTraceOptions.terrainCellSize);
}

void parseReplayTraceAll(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_replayTraceOptions.allObjects = true;
}
#endif

// -logicProfile <milliseconds>: print logic frames slower than that, with what they
// were spent on, and a summary at the end (Common/LogicFrameProfiler.h).
void parseLogicProfile(CommandLineArguments& arguments) {
    if (arguments.nextStartsWithDigit()) {
        if (const std::optional<double> milliseconds = arguments.nextDouble()) {
            TheLogicFrameProfiler.start(*milliseconds);
            return;
        }
    }
    TheLogicFrameProfiler.start(16.0);  // no number: 16 ms, one frame at 60 fps
}

// -testMapCells <x,y;x,y;...> (Common/TestMap.h)
void parseTestMapCells(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.cells);
}

// -testMapListObjects <template;template;...> (Common/TestMap.h)
void parseTestMapListObjects(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.listObjects);
}

// -testMapRallyPoint <name,x,y,frame> (Common/TestMap.h)
void parseTestMapRallyPoint(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.rallyPoint);
}

// -testMapBuild <name,button,frame;...> (Common/TestMap.h)
void parseTestMapBuild(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.build);
}

// -testMapLookAt <name,frame;...> (Common/TestMap.h)
void parseTestMapLookAt(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.lookAt);
}

// -onlineServer <url>: the END relay server of the Online button
// (GameNetwork/OnlineRelay.h), e.g. ws://127.0.0.1:8790/relay for a test server.
void parseOnlineServer(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> url = arguments.next()) {
        TheOnlineRelay.setServerOverride(*url);
    }
}

// The main menu's check for a newer END (Common/UpdateCheck.h): -noUpdateCheck
// switches it off (the test scripts pass it), -updateCheckUrl <url> reads another latest.json (a file:// path is read
// from the disk, nothing goes to the network: the UI check), -updateCheckDevBuild checks in a build with uncommitted
// changes or a debug build too.
void parseNoUpdateCheck(CommandLineArguments& arguments) {
    TheUpdateCheck.disable();
}

void parseUpdateCheckUrl(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> url = arguments.next()) {
        TheUpdateCheck.setSourceOverride(*url);
    }
}

void parseUpdateCheckDevBuild(CommandLineArguments& arguments) {
    TheUpdateCheck.allowDevelopmentBuild();
}

// -testMapAIFaction, -testMapAIStart, -testMapAITeam, -testMapAIDifficulty, -testMapAttack, -testMapAttackGround and
// -testMapShots (Common/TestMap.h): each takes one argument, kept as written.
void parseTestMapAIFaction(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiFactions);
}

void parseTestMapAIStart(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiStarts);
}

void parseTestMapAITeam(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiTeams);
}

void parseTestMapAIDifficulty(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiDifficulty);
}

void parseTestMapAttack(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.attack);
}

void parseTestMapAttackGround(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.attackGround);
}

void parseTestMapShots(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.shots);
}

// -testMapProjectiles <template;...> (Common/TestMap.h).
void parseTestMapProjectiles(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.projectiles);
}

// -testMapFirstMap <map> (Common/TestMap.h).
void parseTestMapFirstMap(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.firstMap);
}

// -testMapTrackObjects <frames> (Common/TestMap.h).
void parseTestMapTrackObjects(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.trackObjectsFrames);
}

// -testMapCrcLog <first>-<last> and -testMapCrcTrace <frame> (Common/TestMap.h).
void parseTestMapCrcLog(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.crcLog);
}

void parseTestMapCrcTrace(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.crcTraceFrame);
}

// -testMapSelect, -testMapMove, -testMapAudioLog (Common/TestMap.h).
void parseTestMapSelect(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.select);
}

void parseTestMapMove(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.move);
}

void parseTestMapAgent(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.agentFrames);
}

void parseTestMapAgentCounters(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.agentCounters);
}

void parseTestMapAudioLog(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.audioLog = TRUE;
}

// -testMapKill <name,DEATH_TYPE,frame;...> (Common/TestMap.h)
void parseTestMapKill(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.kill);
}

// -testMapFollow <frame;...> (Common/TestMap.h)
void parseTestMapFollow(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.follow);
}

// -testMapTeam <n> (Common/TestMap.h)
void parseTestMapTeam(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.team);
}

// -testMapResult and -testMapDeathLog (Common/TestMap.h)
void parseTestMapResult(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.result = TRUE;
}

void parseTestMapDeathLog(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.deathLog = TRUE;
}

// -testMapCameraAt <x,y,frame[,zoom];...> (Common/TestMap.h)
void parseTestMapCameraAt(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.cameraAt);
}

// -testMapRoads: the drawn road segments (Common/TestMap.h).
void parseTestMapRoads(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.roads = TRUE;
}

// -testMapMusicScripts: the music scripts after the run (Common/TestMap.h).
void parseTestMapMusicScripts(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.musicScripts = TRUE;
}

// -testMapThen <map> (Common/TestMap.h).
void parseTestMapThen(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.thenMap);
}

// -testMapAnimations <skeleton.clip;...> (Common/TestMap.h).
void parseTestMapAnimations(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.animations);
}

// -testMapRealTime: headless frames at the game's speed (Common/TestMap.h).
void parseTestMapRealTime(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.realTime = TRUE;
}

// -testMapSaveFrame <frame> (Common/TestMap.h)
void parseTestMapSaveFrame(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.saveFrame);
}

// -shellClicks "<window>,<seconds>;..." (GameClient/ShellClicks.h)
void parseShellClicks(CommandLineArguments& arguments) {
    if (const std::optional<std::string_view> clicks = arguments.next()) {
        if (!TheShellClicks.parse(*clicks)) {
            std::cerr << std::format("SHELL_CLICK error: -shellClicks '{}' is not \"<window>,<seconds>;...\"\n",
                                     *clicks);
        }
        // A scripted run: no update check unless -updateCheckUrl names one.
        TheUpdateCheck.markScriptedRun();
    }
}

// -testMapLoadFile <save> (Common/TestMap.h)
void parseTestMapLoadFile(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.loadFile);
}

void parseTestMapFrames(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.frames);
}

// -frameHitchLog [milliseconds]: write every frame longer than that (default 50)
// to FrameHitches.log in the user data folder (Common/FrameHitchLog.h).
void parseFrameHitchLog(CommandLineArguments& arguments) {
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
void parseListMaps(CommandLineArguments& arguments) {
    MapListReport::request();
    parseHeadless(arguments);
    TheWritableGlobalData->m_shellMapOn = FALSE;
    rts::ClientInstance::setMultiInstance(TRUE);
    rts::ClientInstance::skipPrimaryInstance();
}

void parseLanNamesCheck(CommandLineArguments& arguments) {
    TheLanNamesCheck.requested = TRUE;
    TheWritableGlobalData->m_shellMapOn = FALSE;
    TheWritableGlobalData->m_playIntro = FALSE;
    TheWritableGlobalData->m_playSizzle = FALSE;
}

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

// Initial Params are parsed before Windows Creation.
// Note that except for TheGlobalData, no other global objects exist yet when these are parsed.
// std::array instead of a C array (std::to_array counts the entries).
// parametersForStartup and parametersForEngineInit, not params...: no abbreviations.
static const auto parametersForStartup = std::to_array<CommandLineParam>({
    // Force loose files on disk to override mod archives (#397)
    {"-looseWins", parseLooseWins},
    // The END relay server (GameNetwork/OnlineRelay.h)
    {"-onlineServer", parseOnlineServer},
    // The update check (Common/UpdateCheck.h)
    {"-noUpdateCheck", parseNoUpdateCheck},
    {"-updateCheckUrl", parseUpdateCheckUrl},
    {"-updateCheckDevBuild", parseUpdateCheckDevBuild},

    {"-win", parseWin},
    {"-fullscreen", parseNoWin},

    // TheSuperHackers @feature helmutbuhler 11/04/2025
    // This runs the game without a window, graphics, input and audio. You can combine this with -replay
    {"-headless", parseHeadless},
    {"-headlessFullData", parseHeadlessFullData},

    // TheSuperHackers @feature helmutbuhler 13/04/2025
    // Play back a replay. Pass the filename including .rep afterwards.
    // You can pass this multiple times to play back multiple replays.
    // You can also include wildcards. The file must be in the replay folder or in a subfolder.
    {"-replay", parseReplay},
    {"-replaySaveFrame", parseReplaySaveFrame},
    // Time every logic frame and print the slow ones (Common/LogicFrameProfiler.h).
    {"-logicProfile", parseLogicProfile},
#if RTS_ZEROHOUR
    // Write what happens in the replay to a text file (GameLogic/ReplayTrace.h).
    {"-replayTrace", parseReplayTrace},
    {"-replayTraceMoney", parseReplayTraceMoney},
    {"-replayTracePositions", parseReplayTracePositions},
    {"-replayTraceTerrain", parseReplayTraceTerrain},
    {"-replayTraceAll", parseReplayTraceAll},
#endif

    // TheSuperHackers @feature helmutbuhler 23/05/2025
    // Simulate each replay in a separate process and use 1..N processes at the same time.
    // (If you have 4 cores, call it with -jobs 4)
    // If you do not call this, all replays will be simulated in sequence in the same process.
    {"-jobs", parseJobs},

    // TheSuperHackers @feature CryoTheRenegade 14/08/2026
    // Use the current working directory as provided by the OS, or an explicit path.
    // The last successful selection wins; otherwise use the executable directory.
    {"-setCwd", parseSetCwd},
    {"-useCwd", parseUseCwd},

    // Support -assetPath and -generalsAssetPath for launcher workspaces
    {"-assetPath", parseAssetPath},
#if RTS_ZEROHOUR
    {"-generalsAssetPath", parseGeneralsAssetPath},
#endif
    // The user data folder (the endrts:// command passes it: MapLinkStartCommand).
    {"-userDataDir", parseUserDataDirectory},

    // Start a map at once, as a skirmish or a mission (Common/TestMap.h)
    {"-testMap", parseTestMap},
    {"-testMapFaction", parseTestMapFaction},
    {"-testMapAI", parseTestMapAI},
    {"-testMapAIDifficulty", parseTestMapAIDifficulty},
    {"-testMapStart", parseTestMapStart},
    {"-testMapColor", parseTestMapColor},
    {"-testMapFrames", parseTestMapFrames},
    {"-testMapSeed", parseTestMapSeed},
    {"-testMapObject", parseTestMapObject},
    {"-testMapSaveFrame", parseTestMapSaveFrame},
    {"-testMapLoadFile", parseTestMapLoadFile},
    {"-shellClicks", parseShellClicks},
    {"-testMapCells", parseTestMapCells},
    {"-testMapListObjects", parseTestMapListObjects},
    {"-testMapRallyPoint", parseTestMapRallyPoint},
    {"-testMapBuild", parseTestMapBuild},
    {"-testMapLookAt", parseTestMapLookAt},
    {"-testMapCameraAt", parseTestMapCameraAt},
    {"-testMapRoads", parseTestMapRoads},
    {"-testMapAIFaction", parseTestMapAIFaction},
    {"-testMapAIStart", parseTestMapAIStart},
    {"-testMapAITeam", parseTestMapAITeam},
    {"-testMapAttack", parseTestMapAttack},
    {"-testMapAttackGround", parseTestMapAttackGround},
    {"-testMapShots", parseTestMapShots},
    {"-testMapProjectiles", parseTestMapProjectiles},
    {"-testMapFirstMap", parseTestMapFirstMap},
    {"-testMapTrackObjects", parseTestMapTrackObjects},
    {"-testMapRealTime", parseTestMapRealTime},
    {"-testMapMusicScripts", parseTestMapMusicScripts},
    {"-testMapAnimations", parseTestMapAnimations},
    {"-testMapThen", parseTestMapThen},
    {"-testMapSelect", parseTestMapSelect},
    {"-testMapMove", parseTestMapMove},
    {"-testMapAgent", parseTestMapAgent},
    {"-testMapAgentCounters", parseTestMapAgentCounters},
    {"-testMapAudioLog", parseTestMapAudioLog},
    {"-testMapKill", parseTestMapKill},
    {"-testMapTeam", parseTestMapTeam},
    {"-testMapResult", parseTestMapResult},
    {"-testMapDeathLog", parseTestMapDeathLog},
    {"-testMapFollow", parseTestMapFollow},
    {"-testMapCrcLog", parseTestMapCrcLog},
    {"-testMapCrcTrace", parseTestMapCrcTrace},
    {"-frameHitchLog", parseFrameHitchLog},

    // A LAN game without a window, for tests (Common/LanTest.h)
    {"-lanTest", parseLanTest},
    {"-lanNamesCheck", parseLanNamesCheck},
    // The map dialog's lists, printed (Common/MapListReport.h)
    {"-listMaps", parseListMaps},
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
    // A campaign's missions in one process, for tests (Common/CampaignTest.h)
    {"-campaignTest", parseCampaignTest},
    {"-campaignTestMission", parseCampaignTestMission},
    {"-campaignTestMissions", parseCampaignTestMissions},
    {"-campaignTestFrames", parseCampaignTestFrames},
    {"-campaignTestSeed", parseCampaignTestSeed},
    {"-campaignTestDifficulty", parseCampaignTestDifficulty},
    {"-campaignTestQuit", parseCampaignTestQuit},
});

// The folders a launcher chooses with variables (a .cmd setting GENERALSX_USER_DATA_DIR
// and CNC_GENERALS_ZH_PATH) can come as arguments too: the endrts:// command passes them so (end_links::MapLinkStartCommand),
// since a start by a link cannot have the launcher's variables. Each becomes its variable before GlobalData exists, so
// every reader (the user data path, the splash image, the mouse cursors, the file systems, the game data search) sees
// the same folder as when the launcher set it. An argument wins over a variable.
static void exportLauncherFolderArguments() {
    struct FolderArgument {
        std::string_view name;

        const char* variable;
    };
    static constexpr std::array<FolderArgument, 3> folderArguments{{
        {"-userDataDir", "GENERALSX_USER_DATA_DIR"},
        {"-assetPath", "CNC_GENERALS_ZH_PATH"},
        {"-generalsAssetPath", "CNC_GENERALS_PATH"},
    }};
#ifndef _WIN32
    extern int __argc;
    extern char** __argv;
#endif
    for (int argumentIndex = 1; argumentIndex + 1 < __argc; ++argumentIndex) {
        std::string_view argument = __argv[argumentIndex];
        if (argument.size() > 2 && argument.substr(0, 2) == "--") {
            argument.remove_prefix(1);
        }
        for (const FolderArgument& folderArgument: folderArguments) {
            if (argument.size() != folderArgument.name.size() ||
                strnicmp(argument.data(), folderArgument.name.data(), argument.size()) != 0) {
                continue;
            }
            const char* value = __argv[argumentIndex + 1];
#ifdef _WIN32
            _putenv_s(folderArgument.variable, value);
#else
            setenv(folderArgument.variable, value, 1);
#endif
        }
    }
}

// Parsed on its own, before GameData.ini is loaded, so the mod's archives are mounted
// in time for its GameData.ini to override the retail one.
// std::array instead of a C array.
static const std::array<CommandLineParam, 1> paramsForModInit = {{
    {"-mod", parseMod},
}};

// These Params are parsed during Engine Init after GameData.ini is loaded
// std::array instead of a C array (std::to_array counts the entries).
static const auto parametersForEngineInit = std::to_array<CommandLineParam>({
    {"-nologo", parseNoLogo},  // TheSuperHackers @tweak Is now available in Release builds.
    {"-noshellmap", parseNoShellMap},
    {"-noShellAnim", parseNoWindowAnimation},  // TheSuperHackers @tweak Is now available in Release builds.
    {"-xres", parseXRes},
    {"-yres", parseYRes},
    {"-fullVersion", parseFullVersion},
    {"-particleEdit", parseParticleEdit},
    {"-scriptDebug", parseScriptDebug},
    {"-playStats", parsePlayStats},
    {"-noshaders", parseNoShaders},
    {"-quickstart", parseQuickStart},
    {"-useWaveEditor", parseUseWaveEditor},

    // TheSuperHackers @feature bobtista 22/07/2026 Load a save game file from the command line.
    {"-loadsave", parseLoadSave},

    // TheSuperHackers @feature bobtista 08/08/2026 Play a replay file from the command line.
    {"-loadreplay", parseLoadReplay},

    // TheSuperHackers @feature bobtista 08/08/2026 Continue replay playback on CRC mismatches and only log them.
    {"-ignoreReplaySyncErrors", parseIgnoreReplaySyncErrors},

    // TheSuperHackers @feature xezon 03/08/2025 Force full viewport for 'Control Bar Pro' Addons like GenTool did it.
    {"-forcefullviewport", parseFullViewport},

    // Is now available in Release builds: test runs with a window stay silent.
    {"-noaudio", parseNoAudio},

#if defined(RTS_DEBUG)
    {"-map", parseMapName},
    {"-nomusic", parseNoMusic},
    {"-novideo", parseNoVideo},
    {"-noLogOrCrash", parseNoLogOrCrash},
    {"-FPUPreserve", parseFPUPreserve},
    {"-benchmark", parseBenchmark},
#ifdef DUMP_PERF_STATS
    {"-stats", parseStats},
#endif
    {"-saveStats", parseSaveStats},
    {"-localMOTD", parseLocalMOTD},
    {"-UseCSF", parseUseCSF},
    {"-NoInputDisable", parseNoInputDisable},
#endif
#ifdef DEBUG_CRC
    // TheSuperHackers @info helmutbuhler 04/09/2025
    // The following arguments are useful for CRC debugging.
    // Note that you need to have a debug or internal configuration build in order to use this.
    // Release configuration also works if RELEASE_DEBUG_LOGGING is defined in Debug.h
    // Also note that all players need to play in the same configuration, otherwise mismatch will
    // occur almost immediately.
    // Try this if you want to play the game and have useful debug information in case mismatch occurs:
    // -ignoreAsserts -DebugCRCFromFrame 0 -VerifyClientCRC -LogObjectCRCs -NetCRCInterval 1
    // After mismatch occurs, you can examine the logfile and also reproduce the crc from the replay with this (and diff that with the log):
    // -ignoreAsserts -DebugCRCFromFrame xxx -LogObjectCRCs -SaveDebugCRCPerFrame crc

    // After which frame to log crc logging. Call with 0 to log all frames and with -1 to log none (default).
    {"-DebugCRCFromFrame", parseDebugCRCFromFrame},

    // Last frame to log
    {"-DebugCRCUntilFrame", parseDebugCRCUntilFrame},

    // Save data involving CRC calculation to a binary file. (This isn't that useful.)
    {"-KeepCRCSaves", parseKeepCRCSave},

    // TheSuperHackers @feature helmutbuhler 04/09/2025
    // Store CRC Debug Logging into a separate file for each frame.
    // Pass the foldername after this where those files are to be stored.
    // This is useful for replay analysis.
    // Note that the passed folder is deleted if it already exists for every started game.
    {"-SaveDebugCRCPerFrame", parseSaveDebugCRCPerFrame},

    {"-CRCLogicModuleData", parseCRCLogicModuleData},
    {"-CRCClientModuleData", parseCRCClientModuleData},

    // Verify that Game Logic CRC doesn't change during client update.
    // Client update is only for visuals and not supposed to change the crc.
    // (This is implemented using CRCVerification class in GameEngine::update)
    {"-VerifyClientCRC", parseVerifyClientCRC},

    // Write out binary crc data pre and post client update to "clientPre.crc" and "clientPost.crc"
    {"-ClientDeepCRC", parseClientDeepCRC},

    // Log CRC of Objects and Weapons (See Object::crc and Weapon::crc)
    {"-LogObjectCRCs", parseLogObjectCRCs},

    // Number of frames between each CRC check between all players in multiplayer games
    // (if not all crcs are equal, mismatch occurs).
    {"-NetCRCInterval", parseNetCRCInterval},

    // Number of frames between each CRC that is written to replay files in singleplayer games.
    {"-ReplayCRCInterval", parseReplayCRCInterval},
#endif
#if defined(RTS_DEBUG)
    {"-saveAllStats", parseSaveAllStats},
    {"-noDraw", parseNoDraw},
    {"-nomilcap", parseNoMilCap},
    {"-nofade", parseNoFade},
    {"-nomovecamera", parseNoMoveCamera},
    {"-nocinematic", parseNoCinematic},
    {"-packetloss", parsePacketLoss},
    {"-latAvg", parseLatencyAverage},
    {"-latAmp", parseLatencyAmplitude},
    {"-latPeriod", parseLatencyPeriod},
    {"-latNoise", parseLatencyNoise},
    {"-noViewLimit", parseNoViewLimit},
    {"-lowDetail", parseLowDetail},
    {"-noDynamicLOD", parseNoDynamicLOD},
    {"-noStaticLOD", parseNoStaticLOD},
    {"-fps", parseFPSLimit},
    {"-wireframe", parseWireframe},
    {"-showCollision", parseShowCollision},
    {"-noShowClientPhysics", parseNoShowClientPhysics},
    {"-showTerrainNormals", parseShowTerrainNormals},
    {"-stateMachineDebug", parseStateMachineDebug},
    {"-jabber", parseJabber},
    {"-munkee", parseMunkee},
    {"-displayDebug", parseDisplayDebug},
    {"-file", parseFile},

    //	{ "-preload", parsePreload },

    {"-preloadEverything", parsePreloadEverything},
    {"-logAssets", parseLogAssets},
    {"-netMinPlayers", parseNetMinPlayers},
    {"-DemoLoadScreen", parseDemoLoadScreen},
    {"-cameraDebug", parseCameraDebug},
    {"-logToCon", parseLogToConsole},
    {"-vTune", parseVTune},
    {"-selectTheUnselectable", parseSelectAll},
    {"-RunAhead", parseRunAhead},
#if ENABLE_CONFIGURABLE_SHROUD
    {"-noshroud", parseNoShroud},
#endif
    {"-forceBenchmark", parseForceBenchmark},
    {"-buildmapcache", parseBuildMapCache},
    {"-noshadowvolumes", parseNoShadows},
    {"-nofx", parseNoFX},
    {"-ignoresync", parseSync},
    {"-shellmap", parseShellMap},
    {"-winCursors", parseWinCursors},
    {"-constantDebug", parseConstantDebug},
    {"-seed", parseSeed},
    {"-noagpfix", parseIncrAGPBuf},
    {"-noFPSLimit", parseNoFPSLimit},
    {"-dumpAssetUsage", parseDumpAssetUsage},
    {"-jumpToFrame", parseJumpToFrame},
    {"-updateImages", parseUpdateImages},
    {"-showTeamDot", parseShowTeamDot},
    {"-extraLogging", parseExtraLogging},
#endif

#ifdef DEBUG_LOGGING
    {"-setDebugLevel", parseSetDebugLevel},
    {"-clearDebugLevel", parseClearDebugLevel},
#endif

#ifdef DEBUG_CRASHING
    {"-ignoreAsserts", parseIgnoreAsserts},
#endif

#ifdef DEBUG_STACKTRACE
    {"-ignoreStackTrace", parseIgnoreStackTrace},
#endif

//-allAdvice feature
//{ "-allAdvice", parseAllAdvice },

#if defined(RTS_DEBUG) || defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
    {"-preload", parsePreload},
#endif

});

static void parseCommandLine(const CommandLineParam* params, int numParams, BoolVector& parsedArguments) {
    // Startup parsing can run from static constructors, before WinMain.
#ifndef _WIN32
    extern int __argc;
    extern char** __argv;
#endif
    int argc = __argc;
    char** argv = __argv;
    if (argc > 0) {
        // Skip the first argument which is the executable file name.
        argc -= 1;
        argv += 1;
    }

    // Preserve arguments recorded by the earlier parsing phase.
    parsedArguments.resize(argc, FALSE);

#ifdef DEBUG_LOGGING
    DEBUG_LOG(("Command-line args:"));
    int debugFlags = DebugGetFlags();
    DebugSetFlags(debugFlags & ~DEBUG_FLAG_PREPEND_TIME);  // turn off timestamps
    for (int debugArg = 0; debugArg < argc; ++debugArg) {
        DEBUG_LOG((" %s", argv[debugArg]));
    }
    DEBUG_LOG_RAW(("\n"));
    DebugSetFlags(debugFlags);  // turn timestamps back on iff they were on before
#endif  // DEBUG_LOGGING

    // Match complete option names without case sensitivity. Each handler reads
    // the arguments it consumes after the option.
    for (int parsedArgCount, arg = 0; arg < argc; arg += parsedArgCount) {
        parsedArgCount = 1;
        // Skip when already parsed by another pass.
        // .at() instead of [] (the vector holds argc entries).
        if (parsedArguments.at(arg)) {
            continue;
        }

        // Accept GNU-style "--flag" aliases for existing "-flag" command line options.
        const char* normalizedArg = argv[arg];
        if (normalizedArg != nullptr && normalizedArg[0] == '-' && normalizedArg[1] == '-') {
            normalizedArg += 1;
        }

        for (int param = 0; param < numParams; ++param) {
            if (stricmp(normalizedArg, params[param].name.data()) != 0) {
                continue;
            }

            CommandLineArguments arguments(std::span<char* const>(argv, argc), arg);
            params[param].parser(arguments);
            parsedArgCount = static_cast<int>(arguments.consumedCount());
            for (const std::string& error: arguments.errors()) {
                std::cerr << std::format("COMMAND_LINE error: {}\n", error);
            }
            for (int i = 0; i < parsedArgCount && arg + i < argc; ++i) {
                parsedArguments.at(arg + i) = TRUE;
            }
            break;
        }
    }
}

// No abbreviation: argumentIndex.
bool CommandLine::wasCommandLineArgumentParsed(int argumentIndex) {
    if (TheGlobalData == nullptr) {
        return false;
    }

    const BoolVector& parsedArguments = TheGlobalData->m_commandLineData.m_parsedArguments;
    return argumentIndex >= 0 && argumentIndex < static_cast<int>(parsedArguments.size()) &&
           parsedArguments[argumentIndex];
}

void createGlobalData() {
    if (TheGlobalData == nullptr) {
        TheWritableGlobalData = NEW GlobalData;
    }
}

void CommandLine::parseCommandLineForStartup() {
    // Before GlobalData makes the user data path from GENERALSX_USER_DATA_DIR.
    if (TheGlobalData == nullptr) {
        exportLauncherFolderArguments();
    }

    // We need the GlobalData initialized before parsing the command line.
    // Note that this function is potentially called multiple times and only initializes the first time.
    createGlobalData();

    if (TheGlobalData->m_commandLineData.m_hasParsedCommandLineForStartup) {
        return;
    }
    TheWritableGlobalData->m_commandLineData.m_hasParsedCommandLineForStartup = true;

    parseCommandLine(parametersForStartup.data(),
                     static_cast<int>(parametersForStartup.size()),
                     TheWritableGlobalData->m_commandLineData.m_parsedArguments);

    // Restrict default executable working directory fallback to Windows
    // On POSIX/Linux/Flatpak, binaries reside in system paths (/app/bin) while game assets reside in CWD/data dirs.
#ifdef _WIN32
    if (!rts::WorkingDirectory::hasSetWorkingDirectory()) {
        rts::WorkingDirectory::setExecutableWorkingDirectory();
    }
#endif
}

void CommandLine::parseCommandLineForModInit() {
    createGlobalData();

    DEBUG_ASSERTCRASH(TheGlobalData->m_commandLineData.m_hasParsedCommandLineForStartup,
                      ("parseCommandLineForStartup is expected to be called before parseCommandLineForModInit\n"));
    DEBUG_ASSERTCRASH(!TheGlobalData->m_commandLineData.m_hasParsedCommandLineForEngineInit,
                      ("parseCommandLineForModInit is expected to be called before parseCommandLineForEngineInit\n"));

    parseCommandLine(paramsForModInit.data(),
                     static_cast<int>(paramsForModInit.size()),
                     TheWritableGlobalData->m_commandLineData.m_parsedArguments);
}

void CommandLine::parseCommandLineForEngineInit() {
    createGlobalData();

    DEBUG_ASSERTCRASH(TheGlobalData->m_commandLineData.m_hasParsedCommandLineForStartup,
                      ("parseCommandLineForStartup is expected to be called before parseCommandLineForEngineInit\n"));
    DEBUG_ASSERTCRASH(!TheGlobalData->m_commandLineData.m_hasParsedCommandLineForEngineInit,
                      ("parseCommandLineForEngineInit is expected to be called once only\n"));
    TheWritableGlobalData->m_commandLineData.m_hasParsedCommandLineForEngineInit = true;

    parseCommandLine(parametersForEngineInit.data(),
                     static_cast<int>(parametersForEngineInit.size()),
                     TheWritableGlobalData->m_commandLineData.m_parsedArguments);

    // Headless runs and test harnesses are silent. GameData.ini (AudioOn = Yes)
    // has just undone what parseHeadless set, so it is applied again here. GENERALSX_NO_AUDIO=1 does what -noaudio
    // does for games started by a tool that sets no arguments of its own (the END Editor's UI checks press Play).
    const char* noAudioVariable = getenv("GENERALSX_NO_AUDIO");
    const bool noAudioRequested = noAudioVariable != nullptr && std::string_view(noAudioVariable) == "1";
    if (TheGlobalData->m_headless || noAudioRequested) {
        turnAudioOff();
    }
}
