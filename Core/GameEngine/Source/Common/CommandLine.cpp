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

// Retval is number of cmd-line args eaten
// A named alias without abbreviations.
using ParameterParser = Int (*)(char* args[], int num);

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
Int parseNoLogOrCrash(char* args[], int) {
    DEBUG_CRASH(("-NoLogOrCrash not supported in this build"));
    return 1;
}

//=============================================================================
//=============================================================================
Int parseWin(char* args[], int) {
    TheWritableGlobalData->m_windowed = true;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoMusic(char* args[], int) {
    TheWritableGlobalData->m_musicOn = false;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoVideo(char* args[], int) {
    TheWritableGlobalData->m_videoOn = false;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseFPUPreserve(char* args[], int argc) {
    if (argc > 1) {
        DX8Wrapper_PreserveFPU = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
//=============================================================================
Int parseUseWaveEditor(char* args[], int num) {
    TheWritableGlobalData->m_usingWaterTrackEditor = TRUE;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseFullViewport(char* args[], int num) {
    TheWritableGlobalData->m_viewportHeightScale = 1.0f;

    return 1;
}

#if defined(RTS_DEBUG)

//=============================================================================
//=============================================================================
Int parseUseCSF(char* args[], int) {
    g_useStringFile = FALSE;
    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoInputDisable(char* args[], int) {
    TheWritableGlobalData->m_disableScriptedInputDisabling = true;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoFade(char* args[], int) {
    TheWritableGlobalData->m_disableCameraFade = true;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoMilCap(char* args[], int) {
    TheWritableGlobalData->m_disableMilitaryCaption = true;

    return 1;
}
#endif  // RTS_DEBUG

//=============================================================================
//=============================================================================
Int parseDebugCRCFromFrame(char* args[], int argc) {
#ifdef DEBUG_CRC
    if (argc > 1) {
        TheCRCFirstFrameToLog = atoi(args[1]);
    }
#endif
    return 2;
}

//=============================================================================
//=============================================================================
Int parseDebugCRCUntilFrame(char* args[], int argc) {
#ifdef DEBUG_CRC
    if (argc > 1) {
        TheCRCLastFrameToLog = atoi(args[1]);
    }
#endif
    return 2;
}

//=============================================================================
//=============================================================================
Int parseKeepCRCSave(char* args[], int argc) {
#ifdef DEBUG_CRC
    g_keepCRCSaves = TRUE;
#endif
    return 1;
}

//=============================================================================
//=============================================================================
Int parseSaveDebugCRCPerFrame(char* args[], int argc) {
#ifdef DEBUG_CRC
    if (argc > 1) {
        g_saveDebugCRCPerFrame = TRUE;
        g_saveDebugCRCPerFrameDir = args[1];
        if (TheCRCFirstFrameToLog == -1) {
            TheCRCFirstFrameToLog = 0;
        }
    }
#endif
    return 2;
}

//=============================================================================
//=============================================================================
Int parseCRCLogicModuleData(char* args[], int argc) {
#ifdef DEBUG_CRC
    g_crcModuleDataFromLogic = TRUE;
#endif
    return 1;
}

//=============================================================================
//=============================================================================
Int parseCRCClientModuleData(char* args[], int argc) {
#ifdef DEBUG_CRC
    g_crcModuleDataFromClient = TRUE;
#endif
    return 1;
}

//=============================================================================
//=============================================================================
Int parseClientDeepCRC(char* args[], int argc) {
#ifdef DEBUG_CRC
    g_clientDeepCRC = TRUE;
#endif
    return 1;
}

//=============================================================================
//=============================================================================
Int parseVerifyClientCRC(char* args[], int argc) {
#ifdef DEBUG_CRC
    g_verifyClientCRC = TRUE;
#endif
    return 1;
}

//=============================================================================
//=============================================================================
Int parseLogObjectCRCs(char* args[], int argc) {
#ifdef DEBUG_CRC
    g_logObjectCRCs = TRUE;
#endif
    return 1;
}

//=============================================================================
//=============================================================================
Int parseNetCRCInterval(char* args[], int argc) {
#if defined(DEBUG_CRC) && !RETAIL_COMPATIBLE_NETWORKING
    if (argc > 1) {
        NET_CRC_INTERVAL = atoi(args[1]);
    }
#endif
    return 2;
}

//=============================================================================
//=============================================================================
Int parseReplayCRCInterval(char* args[], int argc) {
#ifdef DEBUG_CRC
    if (argc > 1) {
        REPLAY_CRC_INTERVAL = atoi(args[1]);
    }
#endif
    return 2;
}

//=============================================================================
//=============================================================================
Int parseNoDraw(char* args[], int argc) {
#ifdef DEBUG_CRC
    TheWritableGlobalData->m_noDraw = TRUE;
#endif
    return 1;
}

#if defined(RTS_DEBUG)

//=============================================================================
//=============================================================================
Int parseLogToConsole(char* args[], int) {
#ifdef ALLOW_DEBUG_UTILS
    DebugSetFlags(DebugGetFlags() | DEBUG_FLAG_LOG_TO_CONSOLE);
#endif
    return 1;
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

Int parseNoAudio(char* args[], int) {
    turnAudioOff();

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoWin(char* args[], int) {
    TheWritableGlobalData->m_windowed = false;

    return 1;
}

Int parseFullVersion(char* args[], int num) {
    if (TheVersion && num > 1) {
        TheVersion->setShowFullVersion(atoi(args[1]) != 0);
    }
    return 1;
}

Int parseNoShadows(char* args[], int) {
    TheWritableGlobalData->m_useShadowVolumes = false;
    TheWritableGlobalData->m_useShadowDecals = false;

    return 1;
}

Int parseMapName(char* args[], int num) {
    if (num == 2) {
        TheWritableGlobalData->m_mapName.set(args[1]);
        ConvertShortMapPathToLongMapPath(TheWritableGlobalData->m_mapName);
    }
    return 1;
}

Int parseHeadless(char* args[], int num) {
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

    return 1;
}

// Headless, but with the data only drawing uses loaded (GlobalData::isHeadlessSlim).
Int parseHeadlessFullData(char* args[], int num) {
    TheWritableGlobalData->m_headlessFullData = TRUE;
    return 1;
}

Int parseReplay(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_simulateReplays.push_back(args[1]);

        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        TheWritableGlobalData->m_shellMapOn = FALSE;

        // Make replay playback possible while other clients (possible retail) are running
        rts::ClientInstance::setMultiInstance(TRUE);
        rts::ClientInstance::skipPrimaryInstance();

        return 2;
    }
    return 1;
}

Int parseJobs(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_simulateReplayJobs = atoi(args[1]);
        if (TheGlobalData->m_simulateReplayJobs < SIMULATE_REPLAYS_SEQUENTIAL ||
            TheGlobalData->m_simulateReplayJobs == 0) {
            printf("Invalid number of jobs: %d\n", TheGlobalData->m_simulateReplayJobs);
            exit(1);
        }
        return 2;
    }
    return 1;
}

Int parseUseCwd(char*[], int) {
    // -useCwd restores the startup working directory.
    rts::WorkingDirectory::setStartupWorkingDirectory();
    return 1;
}

Int parseSetCwd(char* args[], int num) {
    // -setCwd <path> overrides the working directory.
    if (num > 1) {
        rts::WorkingDirectory::setCustomWorkingDirectory(args[1]);
        return 2;
    }
    return 1;
}

// Support -assetPath and -generalsAssetPath for launcher workspaces
Int parseAssetPath(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_assetPath = args[1];
        return 2;
    }
    return 1;
}

#if RTS_ZEROHOUR
Int parseGeneralsAssetPath(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_generalsAssetPath = args[1];
        return 2;
    }
    return 1;
}
#endif

// -userDataDir <folder>: the user data folder (Options.ini, maps, saves, replays),
// as GENERALSX_USER_DATA_DIR. The folder is applied before GlobalData makes its path (exportLauncherFolderArguments);
// here it is only consumed.
Int parseUserDataDirectory(char* args[], int num) {
    if (num > 1) {
        return 2;
    }
    return 1;
}

// A resolution on the command line is the player's choice
// (m_resolutionSource): the display does not replace it with the desktop's.
Int parseXRes(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_xResolution = atoi(args[1]);
        TheWritableGlobalData->m_resolutionSource = ResolutionSource::CommandLine;
        return 2;
    }
    return 1;
}

Int parseYRes(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_yResolution = atoi(args[1]);
        TheWritableGlobalData->m_resolutionSource = ResolutionSource::CommandLine;
        return 2;
    }
    return 1;
}

#if defined(RTS_DEBUG)
//=============================================================================
//=============================================================================
Int parseLatencyAverage(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_latencyAverage = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
//=============================================================================
Int parseLatencyAmplitude(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_latencyAmplitude = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
//=============================================================================
Int parseLatencyPeriod(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_latencyPeriod = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
//=============================================================================
Int parseLatencyNoise(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_latencyNoise = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
//=============================================================================
Int parsePacketLoss(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_packetLoss = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
//=============================================================================
Int parseLowDetail(char* args[], int num) {
    TheWritableGlobalData->m_terrainLOD = TERRAIN_LOD_MIN;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoDynamicLOD(char* args[], int num) {
    TheWritableGlobalData->m_enableDynamicLOD = FALSE;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseNoStaticLOD(char* args[], int num) {
    TheWritableGlobalData->m_enableStaticLOD = FALSE;

    return 1;
}

//=============================================================================
//=============================================================================
Int parseFPSLimit(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_framesPerSecondLimit = atoi(args[1]);
    }
    return 2;
}

//=============================================================================
Int parseNoViewLimit(char* args[], int) {
    TheWritableGlobalData->m_useCameraConstraints = FALSE;

    return 1;
}

Int parseWireframe(char* args[], int) {
    TheWritableGlobalData->m_wireframe = TRUE;

    return 1;
}

Int parseShowCollision(char* args[], int) {
    TheWritableGlobalData->m_showCollisionExtents = TRUE;

    return 1;
}

Int parseNoShowClientPhysics(char* args[], int) {
    TheWritableGlobalData->m_showClientPhysics = FALSE;

    return 1;
}

Int parseShowTerrainNormals(char* args[], int) {
    TheWritableGlobalData->m_showTerrainNormals = TRUE;

    return 1;
}

Int parseStateMachineDebug(char* args[], int) {
    TheWritableGlobalData->m_stateMachineDebug = TRUE;

    return 1;
}

Int parseJabber(char* args[], int) {
    TheWritableGlobalData->m_jabberOn = TRUE;

    return 1;
}

Int parseMunkee(char* args[], int) {
    TheWritableGlobalData->m_munkeeOn = TRUE;

    return 1;
}
#endif  // defined(RTS_DEBUG)

Int parseScriptDebug(char* args[], int) {
    TheWritableGlobalData->m_scriptDebug = TRUE;
    TheWritableGlobalData->m_winCursors = TRUE;

    return 1;
}

Int parseParticleEdit(char* args[], int) {
    TheWritableGlobalData->m_particleEdit = TRUE;
    TheWritableGlobalData->m_winCursors = TRUE;
    TheWritableGlobalData->m_windowed = TRUE;

    return 1;
}

Int parseBuildMapCache(char* args[], int) {
    TheWritableGlobalData->m_buildMapCache = true;

    return 1;
}

#if defined(RTS_DEBUG) || defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
Int parsePreload(char* args[], int num) {
    TheWritableGlobalData->m_preloadAssets = TRUE;

    return 1;
}
#endif

#if defined(RTS_DEBUG)
Int parseDisplayDebug(char* args[], int) {
    TheWritableGlobalData->m_displayDebug = TRUE;

    return 1;
}

Int parseFile(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_initialFile = args[1];
        ConvertShortMapPathToLongMapPath(TheWritableGlobalData->m_initialFile);
    }
    return 2;
}

Int parsePreloadEverything(char* args[], int num) {
    TheWritableGlobalData->m_preloadAssets = TRUE;
    TheWritableGlobalData->m_preloadEverything = TRUE;

    return 1;
}

Int parseLogAssets(char* args[], int num) {
    if (FILE* logFile = fopen("PreloadedAssets.txt", "w")) {  //clear the file
        fclose(logFile);
    }
    TheWritableGlobalData->m_preloadReport = TRUE;

    return 1;
}

/// begin stuff for VTUNE
Int parseVTune(char* args[], int num) {
    TheWritableGlobalData->m_vTune = TRUE;

    return 1;
}
/// end stuff for VTUNE

#endif  // defined(RTS_DEBUG)

Int parseLoadSave(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_loadSaveGame = args[1];
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;

        return 2;
    }
    return 1;
}

Int parseLoadReplay(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_loadReplayGame = args[1];
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;

        return 2;
    }
    return 1;
}

Int parseIgnoreReplaySyncErrors(char* args[], int) {
    TheDebugIgnoreReplaySyncErrors = true;

    return 1;
}

//=============================================================================
//=============================================================================

Int parseNoFX(char* args[], int) {
    TheWritableGlobalData->m_useFX = FALSE;

    return 1;
}

#if defined(RTS_DEBUG) && ENABLE_CONFIGURABLE_SHROUD
Int parseNoShroud(char* args[], int) {
    TheWritableGlobalData->m_shroudOn = FALSE;

    return 1;
}
#endif

Int parseForceBenchmark(char* args[], int) {
    TheWritableGlobalData->m_forceBenchmark = TRUE;

    return 1;
}

Int parseNoMoveCamera(char* args[], int) {
    TheWritableGlobalData->m_disableCameraMovement = true;

    return 1;
}

#if defined(RTS_DEBUG)
Int parseNoCinematic(char* args[], int) {
    TheWritableGlobalData->m_disableCameraMovement = true;
    TheWritableGlobalData->m_disableMilitaryCaption = true;
    TheWritableGlobalData->m_disableCameraFade = true;
    TheWritableGlobalData->m_disableScriptedInputDisabling = true;

    return 1;
}
#endif

Int parseSync(char* args[], int) {
    TheDebugIgnoreSyncErrors = true;

    return 1;
}

Int parseNoShellMap(char* args[], int) {
    TheWritableGlobalData->m_shellMapOn = FALSE;

    return 1;
}

Int parseNoShaders(char* args[], int) {
    TheWritableGlobalData->m_chipSetType = 1;  //force to a voodoo card which uses least amount of features.

    return 1;
}

Int parseNoLogo(char* args[], int) {
    TheWritableGlobalData->m_playIntro = FALSE;
    TheWritableGlobalData->m_playSizzle = FALSE;

    return 1;
}

Int parseShellMap(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_shellMapName = args[1];
    }
    return 2;
}

Int parseNoWindowAnimation(char* args[], int num) {
    TheWritableGlobalData->m_animateWindows = FALSE;

    return 1;
}

Int parseWinCursors(char* args[], int num) {
    TheWritableGlobalData->m_winCursors = TRUE;

    return 1;
}

Int parseQuickStart(char* args[], int num) {
    parseNoLogo(args, num);
    parseNoShellMap(args, num);
    parseNoWindowAnimation(args, num);
    return 1;
}

Int parseConstantDebug(char* args[], int num) {
    TheWritableGlobalData->m_constantDebugUpdate = TRUE;

    return 1;
}

#if defined(RTS_DEBUG)
Int parseExtraLogging(char* args[], int num) {
    TheWritableGlobalData->m_extraLogging = TRUE;

    return 1;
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

Int parseShowTeamDot(char* args[], int num) {
    TheWritableGlobalData->m_showTeamDot = TRUE;

    return 1;
}

#if defined(RTS_DEBUG)
Int parseSelectAll(char* args[], int num) {
    TheWritableGlobalData->m_allowUnselectableSelection = TRUE;

    return 1;
}

Int parseRunAhead(char* args[], Int num) {
    if (num > 2) {
        MIN_RUNAHEAD = atoi(args[1]);
        MAX_FRAMES_AHEAD = atoi(args[2]);
        FRAME_DATA_LENGTH = (MAX_FRAMES_AHEAD + 1) * 2;
    }
    return 3;
}
#endif

Int parseSeed(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_fixedSeed = atoi(args[1]);
    }
    return 2;
}

Int parseIncrAGPBuf(char* args[], int num) {
    TheWritableGlobalData->m_incrementalAGPBuf = TRUE;

    return 1;
}

Int parseNetMinPlayers(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_netMinPlayers = atoi(args[1]);
    }
    return 2;
}

Int parsePlayStats(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_playStats = atoi(args[1]);
    }
    return 2;
}

Int parseDemoLoadScreen(char* args[], int num) {
    TheWritableGlobalData->m_loadScreenDemo = TRUE;

    return 1;
}

#if defined(RTS_DEBUG)
Int parseSaveStats(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_saveStats = TRUE;
        TheWritableGlobalData->m_baseStatsDir = args[1];
    }
    return 2;
}
#endif

#if defined(RTS_DEBUG)
Int parseSaveAllStats(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_saveStats = TRUE;
        TheWritableGlobalData->m_baseStatsDir = args[1];
        TheWritableGlobalData->m_saveAllStats = TRUE;
    }
    return 2;
}
#endif

#if defined(RTS_DEBUG)
Int parseLocalMOTD(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_useLocalMOTD = TRUE;
        TheWritableGlobalData->m_MOTDPath = args[1];
    }
    return 2;
}
#endif

#if defined(RTS_DEBUG)
Int parseCameraDebug(char* args[], int num) {
    TheWritableGlobalData->m_debugCamera = TRUE;

    return 1;
}
#endif

#if defined(RTS_DEBUG)
Int parseBenchmark(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_benchmarkTimer = atoi(args[1]);
        TheWritableGlobalData->m_playStats = atoi(args[1]);
    }
    return 2;
}
#endif

#if defined(RTS_DEBUG)
#ifdef DUMP_PERF_STATS
Int parseStats(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_dumpStatsAtInterval = TRUE;
        TheWritableGlobalData->m_statsInterval = atoi(args[1]);
    }
    return 2;
}
#endif
#endif

#ifdef DEBUG_CRASHING
Int parseIgnoreAsserts(char* args[], int num) {
    if (num > 0) {
        TheWritableGlobalData->m_debugIgnoreAsserts = true;
    }
    return 1;
}
#endif

#ifdef DEBUG_STACKTRACE
Int parseIgnoreStackTrace(char* args[], int num) {
    if (num > 0) {
        TheWritableGlobalData->m_debugIgnoreStackTrace = true;
    }
    return 1;
}
#endif

Int parseNoFPSLimit(char* args[], int num) {
    TheWritableGlobalData->m_useFpsLimit = false;
    TheWritableGlobalData->m_framesPerSecondLimit = 30000;

    return 1;
}

Int parseDumpAssetUsage(char* args[], int num) {
    TheWritableGlobalData->m_dumpAssetUsage = true;

    return 1;
}

Int parseJumpToFrame(char* args[], int num) {
    if (num > 1) {
        parseNoFPSLimit(args, num);
        TheWritableGlobalData->m_noDraw = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseUpdateImages(char* args[], int num) {
    TheWritableGlobalData->m_shouldUpdateTGAToDDS = TRUE;

    return 1;
}

Int parseMod(char* args[], Int num) {
    if (num > 1) {
        AsciiString modPath = args[1];
        if (strchr(modPath.str(), ':') || modPath.startsWith("/") || modPath.startsWith("\\")) {
            // full path passed in.  Don't append base path.
        } else {
            modPath.format("%s%s", TheGlobalData->getPath_UserData().str(), args[1]);
        }
        DEBUG_LOG(("Looking for mod '%s'", modPath.str()));

        if (!TheLocalFileSystem->doesFileExist(modPath.str())) {
            DEBUG_LOG(("Mod does not exist."));
            return 2;  // no such file/dir.
        }

        // now check for dir-ness
        struct _stat statBuf;
        if (_stat(modPath.str(), &statBuf) != 0) {
            DEBUG_LOG(("Could not _stat() mod."));
            return 2;  // could not stat the file/dir.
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

        return 2;
    }
    return 1;
}

#ifdef DEBUG_LOGGING
Int parseSetDebugLevel(char* args[], int num) {
    if (num > 1) {
        // Style: names without abbreviations.
        const AsciiString levelName = args[1];
        for (Int level = 0; level < DEBUG_LEVEL_MAX; ++level) {
            if (levelName == TheDebugLevels[level]) {
                DebugLevelMask |= 1 << level;
                break;
            }
        }
    }
    return 2;
}

Int parseClearDebugLevel(char* args[], int num) {
    if (num > 1) {
        AsciiString val = args[1];
        for (Int debugLevel = 0; debugLevel < DEBUG_LEVEL_MAX; ++debugLevel) {
            if (val == TheDebugLevels[debugLevel]) {
                DebugLevelMask &= ~(1 << debugLevel);
                break;
            }
        }
    }
    return 2;
}
#endif

// Allow loose files on disk to override mod archives (#397)
Int parseLooseWins(char* args[], int num) {
    if (TheWritableGlobalData) {
        TheWritableGlobalData->m_looseFilesWin = TRUE;
    }
    return 1;
}

// -testMap and its options: start a map straight from the
// command line (see Common/TestMap.h). Parsed at startup: a test run may start while the game
// already runs, so it is a second instance.
Int parseTestMap(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.map = args[1];
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
        return 2;
    }
    return 1;
}

Int parseTestMapFaction(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.faction = args[1];
        return 2;
    }
    return 1;
}

Int parseTestMapAI(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.aiCount = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseTestMapStart(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.startPosition = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseTestMapColor(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.color = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseTestMapSeed(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.seed = atoi(args[1]);
        return 2;
    }
    return 1;
}

// -testMapObject <template> (Common/TestMap.h)
Int parseTestMapObject(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.reportObject = args[1];
        return 2;
    }
    return 1;
}

// -replaySaveFrame <frame> (Common/ReplaySimulation.h)
Int parseReplaySaveFrame(char* args[], int num) {
    if (num > 1) {
        ReplaySimulation::setSaveFrame(static_cast<UnsignedInt>(atoi(args[1])));
        return 2;
    }
    return 1;
}

#if RTS_ZEROHOUR
// -replayTrace <file> and its options (GameLogic/ReplayTrace.h).
Int parseReplayTrace(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_replayTraceOptions.file = args[1];
        return 2;
    }
    return 1;
}

Int parseReplayTraceMoney(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_replayTraceOptions.moneyFrames = static_cast<UnsignedInt>(atoi(args[1]));
        return 2;
    }
    return 1;
}

Int parseReplayTracePositions(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_replayTraceOptions.positionFrames = static_cast<UnsignedInt>(atoi(args[1]));
        return 2;
    }
    return 1;
}

Int parseReplayTraceTerrain(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_replayTraceOptions.terrainCellSize = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseReplayTraceAll(char* args[], int) {
    TheWritableGlobalData->m_replayTraceOptions.allObjects = true;
    return 1;
}
#endif

// -logicProfile <milliseconds>: print logic frames slower than that, with what they
// were spent on, and a summary at the end (Common/LogicFrameProfiler.h).
Int parseLogicProfile(char* args[], int num) {
    if (num > 1 && args[1][0] >= '0' && args[1][0] <= '9') {
        TheLogicFrameProfiler.start(atof(args[1]));
        return 2;
    }
    TheLogicFrameProfiler.start(16.0);  // no number: 16 ms, one frame at 60 fps
    return 1;
}

// -testMapCells <x,y;x,y;...> (Common/TestMap.h)
Int parseTestMapCells(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.cells = args[1];
        return 2;
    }
    return 1;
}

// -testMapListObjects <template;template;...> (Common/TestMap.h)
Int parseTestMapListObjects(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.listObjects = args[1];
        return 2;
    }
    return 1;
}

// -testMapRallyPoint <name,x,y,frame> (Common/TestMap.h)
Int parseTestMapRallyPoint(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.rallyPoint = args[1];
        return 2;
    }
    return 1;
}

// -testMapBuild <name,button,frame;...> (Common/TestMap.h)
Int parseTestMapBuild(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.build = args[1];
        return 2;
    }
    return 1;
}

// -testMapLookAt <name,frame;...> (Common/TestMap.h)
Int parseTestMapLookAt(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.lookAt = args[1];
        return 2;
    }
    return 1;
}

// -onlineServer <url>: the END relay server of the Online button
// (GameNetwork/OnlineRelay.h), e.g. ws://127.0.0.1:8790/relay for a test server.
Int parseOnlineServer(char* args[], int num) {
    if (num > 1) {
        TheOnlineRelay.setServerOverride(args[1]);
        return 2;
    }
    return 1;
}

// The main menu's check for a newer END (Common/UpdateCheck.h): -noUpdateCheck
// switches it off (the test scripts pass it), -updateCheckUrl <url> reads another latest.json (a file:// path is read
// from the disk, nothing goes to the network: the UI check), -updateCheckDevBuild checks in a build with uncommitted
// changes or a debug build too.
Int parseNoUpdateCheck(char*[], int) {
    TheUpdateCheck.disable();
    return 1;
}

Int parseUpdateCheckUrl(char* args[], int num) {
    if (num > 1) {
        TheUpdateCheck.setSourceOverride(args[1]);
        return 2;
    }
    return 1;
}

Int parseUpdateCheckDevBuild(char*[], int) {
    TheUpdateCheck.allowDevelopmentBuild();
    return 1;
}

// -testMapAIFaction, -testMapAIStart, -testMapAITeam, -testMapAIDifficulty, -testMapAttack, -testMapAttackGround and
// -testMapShots (Common/TestMap.h): each takes one argument, kept as written.
Int parseTestMapSetting(char* arguments[], int argumentCount, AsciiString& setting) {
    if (argumentCount > 1) {
        setting = arguments[1];
        return 2;
    }
    return 1;
}

Int parseTestMapAIFaction(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.aiFactions);
}

Int parseTestMapAIStart(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.aiStarts);
}

Int parseTestMapAITeam(char* arguments[], int argumentCount) {
    return parseTestMapSetting(arguments,
                               argumentCount,
                               TheWritableGlobalData->m_commandLineData.testMapSettings.aiTeams);
}

Int parseTestMapAIDifficulty(char* arguments[], int argumentCount) {
    return parseTestMapSetting(arguments,
                               argumentCount,
                               TheWritableGlobalData->m_commandLineData.testMapSettings.aiDifficulty);
}

Int parseTestMapAttack(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.attack);
}

Int parseTestMapAttackGround(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.attackGround);
}

Int parseTestMapShots(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.shots);
}

// -testMapProjectiles <template;...> (Common/TestMap.h).
Int parseTestMapProjectiles(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.projectiles);
}

// -testMapFirstMap <map> (Common/TestMap.h).
Int parseTestMapFirstMap(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.firstMap);
}

// -testMapTrackObjects <frames> (Common/TestMap.h).
Int parseTestMapTrackObjects(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.trackObjectsFrames = atoi(args[1]);
        return 2;
    }
    return 1;
}

// -testMapCrcLog <first>-<last> and -testMapCrcTrace <frame> (Common/TestMap.h).
Int parseTestMapCrcLog(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.crcLog);
}

Int parseTestMapCrcTrace(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.crcTraceFrame = atoi(args[1]);
        return 2;
    }
    return 1;
}

// -testMapSelect, -testMapMove, -testMapAudioLog (Common/TestMap.h).
Int parseTestMapSelect(char* arguments[], int argumentCount) {
    return parseTestMapSetting(arguments,
                               argumentCount,
                               TheWritableGlobalData->m_commandLineData.testMapSettings.select);
}

Int parseTestMapMove(char* arguments[], int argumentCount) {
    return parseTestMapSetting(arguments, argumentCount, TheWritableGlobalData->m_commandLineData.testMapSettings.move);
}

Int parseTestMapAgent(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.agentFrames = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseTestMapAgentCounters(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.agentCounters);
}

Int parseTestMapAudioLog(char*[], int) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.audioLog = TRUE;
    return 1;
}

// -testMapKill <name,DEATH_TYPE,frame;...> (Common/TestMap.h)
Int parseTestMapKill(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.kill);
}

// -testMapFollow <frame;...> (Common/TestMap.h)
Int parseTestMapFollow(char* args[], int num) {
    return parseTestMapSetting(args, num, TheWritableGlobalData->m_commandLineData.testMapSettings.follow);
}

// -testMapTeam <n> (Common/TestMap.h)
Int parseTestMapTeam(char* arguments[], int argumentCount) {
    return parseTestMapSetting(arguments, argumentCount, TheWritableGlobalData->m_commandLineData.testMapSettings.team);
}

// -testMapResult and -testMapDeathLog (Common/TestMap.h)
Int parseTestMapResult(char*[], int) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.result = TRUE;
    return 1;
}

Int parseTestMapDeathLog(char*[], int) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.deathLog = TRUE;
    return 1;
}

// -testMapCameraAt <x,y,frame[,zoom];...> (Common/TestMap.h)
Int parseTestMapCameraAt(char* arguments[], int argumentCount) {
    return parseTestMapSetting(arguments,
                               argumentCount,
                               TheWritableGlobalData->m_commandLineData.testMapSettings.cameraAt);
}

// -testMapRoads: the drawn road segments (Common/TestMap.h).
Int parseTestMapRoads(char*[], int) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.roads = TRUE;
    return 1;
}

// -testMapMusicScripts: the music scripts after the run (Common/TestMap.h).
Int parseTestMapMusicScripts(char*[], int) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.musicScripts = TRUE;
    return 1;
}

// -testMapThen <map> (Common/TestMap.h).
Int parseTestMapThen(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.thenMap = args[1];
        return 2;
    }
    return 1;
}

// -testMapAnimations <skeleton.clip;...> (Common/TestMap.h).
Int parseTestMapAnimations(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.animations = args[1];
        return 2;
    }
    return 1;
}

// -testMapRealTime: headless frames at the game's speed (Common/TestMap.h).
Int parseTestMapRealTime(char*[], int) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.realTime = TRUE;
    return 1;
}

// -testMapSaveFrame <frame> (Common/TestMap.h)
Int parseTestMapSaveFrame(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.saveFrame = atoi(args[1]);
        return 2;
    }
    return 1;
}

// -shellClicks "<window>,<seconds>;..." (GameClient/ShellClicks.h)
Int parseShellClicks(char* args[], int num) {
    if (num > 1) {
        if (!TheShellClicks.parse(args[1])) {
            fprintf(stderr, "SHELL_CLICK error: -shellClicks '%s' is not \"<window>,<seconds>;...\"\n", args[1]);
        }
        // A scripted run: no update check unless -updateCheckUrl names one.
        TheUpdateCheck.markScriptedRun();
        return 2;
    }
    return 1;
}

// -testMapLoadFile <save> (Common/TestMap.h)
Int parseTestMapLoadFile(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.loadFile = args[1];
        return 2;
    }
    return 1;
}

Int parseTestMapFrames(char* args[], int num) {
    if (num > 1) {
        TheWritableGlobalData->m_commandLineData.testMapSettings.frames = atoi(args[1]);
        return 2;
    }
    return 1;
}

// -frameHitchLog [milliseconds]: write every frame longer than that (default 50)
// to FrameHitches.log in the user data folder (Common/FrameHitchLog.h).
Int parseFrameHitchLog(char* args[], int num) {
    if (num > 1 && args[1][0] >= '0' && args[1][0] <= '9') {
        TheFrameHitchLog.setCommandLineThreshold(static_cast<std::uint32_t>(atoi(args[1])));
        return 2;
    }
    TheFrameHitchLog.setCommandLineThreshold(50);
    return 1;
}

// -lanNamesCheck: 8 long Cyrillic names through the game options (Common/LanNamesCheck.h).
// -listMaps: print the map dialog's lists and exit (Common/MapListReport.h). Headless
// and a second instance: it may run while the player's game runs and leaves it alone.
Int parseListMaps(char* args[], int num) {
    MapListReport::request();
    parseHeadless(args, num);
    TheWritableGlobalData->m_shellMapOn = FALSE;
    rts::ClientInstance::setMultiInstance(TRUE);
    rts::ClientInstance::skipPrimaryInstance();
    return 1;
}

Int parseLanNamesCheck(char* args[], int num) {
    TheLanNamesCheck.requested = TRUE;
    TheWritableGlobalData->m_shellMapOn = FALSE;
    TheWritableGlobalData->m_playIntro = FALSE;
    TheWritableGlobalData->m_playSizzle = FALSE;
    return 1;
}

// -lanTest: a LAN game without a window (Common/LanTest.h).
Int parseLanTest(char* args[], int num) {
    if (num > 1) {
        const std::string_view role = args[1];
        if (role == "host") {
            TheLanTest.settings.role = LanTestRole::host;
        } else if (role == "join") {
            TheLanTest.settings.role = LanTestRole::join;
        }
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        // Not a "multi instance" client (as -testMap is): that puts a 127.0.0.x address of its own first in the
        // adapter list, and on Windows it is then the only one, so the lobby would not pick what a player's does.
        return 2;
    }
    return 1;
}

Int parseLanTestInteger(char* args[], int num, Int& setting) {
    if (num > 1) {
        setting = atoi(args[1]);
        return 2;
    }
    return 1;
}

Int parseLanTestName(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.name);
}

Int parseLanTestMap(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.map);
}

Int parseLanTestPlayers(char* args[], int num) {
    return parseLanTestInteger(args, num, TheLanTest.settings.players);
}

Int parseLanTestAI(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.ai);
}

Int parseLanTestSlots(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.slots);
}

Int parseLanTestSeed(char* args[], int num) {
    return parseLanTestInteger(args, num, TheLanTest.settings.seed);
}

Int parseLanTestFrames(char* args[], int num) {
    return parseLanTestInteger(args, num, TheLanTest.settings.frames);
}

Int parseLanTestCRCInterval(char* args[], int num) {
    return parseLanTestInteger(args, num, TheLanTest.settings.crcInterval);
}

Int parseLanTestLocalIP(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.localIP);
}

Int parseLanTestJoinIP(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.joinIP);
}

// -lanTestEndBuild <identity> (Common/LanTest.h).
Int parseLanTestEndBuild(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.endBuild);
}

Int parseLanTestTimeout(char* args[], int num) {
    return parseLanTestInteger(args, num, TheLanTest.settings.timeoutSeconds);
}

Int parseLanTestCount(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.count);
}

Int parseLanTestBot(char* args[], int num) {
    TheLanTest.settings.bot = TRUE;
    return 1;
}

Int parseLanTestQuit(char* args[], int num) {
    TheLanTest.settings.quitWhenDone = TRUE;
    return 1;
}

// -lanTestSignIn <stored|telegram|apple|google>: the END bot host signs in to the
// relay as an account (Common/LanTest.h).
Int parseLanTestSignIn(char* args[], int num) {
    return parseTestMapSetting(args, num, TheLanTest.settings.signIn);
}

// -lanTestSurrender: the player surrenders after its last frame (Common/LanTest.h).
Int parseLanTestSurrender(char* args[], int num) {
    TheLanTest.settings.surrender = TRUE;
    return 1;
}

// -botRoom <1v1|2v2|ffa>-<easy|medium|hard>: an END bot pool room, a dedicated
// headless host signed in with its stored token that waits for one person for ever and plays to the end
// (Common/BotRoomConfiguration.h, Common/LanTest.h). Options after it still change its settings.
Int parseBotRoom(char* args[], int num) {
    if (num <= 1) {
        return 1;
    }
    LanTestSettings& settings = TheLanTest.settings;
    settings.botRoom = args[1];
    BotRoomConfiguration configuration;
    settings.botRoomValid = configuration.parse(args[1]);
    if (!settings.botRoomValid) {
        return 2;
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
    return 2;
}

// -campaignTest: a campaign's missions one after another (Common/CampaignTest.h).
Int parseCampaignTest(char* args[], int num) {
    if (num > 1) {
        TheCampaignTest.settings.campaign = args[1];
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
        return 2;
    }
    return 1;
}

Int parseCampaignTestMission(char* args[], int num) {
    return parseLanTestInteger(args, num, TheCampaignTest.settings.firstMission);
}

Int parseCampaignTestMissions(char* args[], int num) {
    return parseLanTestInteger(args, num, TheCampaignTest.settings.missions);
}

Int parseCampaignTestFrames(char* args[], int num) {
    return parseLanTestInteger(args, num, TheCampaignTest.settings.frames);
}

Int parseCampaignTestSeed(char* args[], int num) {
    return parseLanTestInteger(args, num, TheCampaignTest.settings.seed);
}

Int parseCampaignTestDifficulty(char* args[], int num) {
    if (num > 1) {
        const std::string_view difficulty = args[1];
        if (difficulty == "easy") {
            TheCampaignTest.settings.difficulty = DIFFICULTY_EASY;
        } else if (difficulty == "hard") {
            TheCampaignTest.settings.difficulty = DIFFICULTY_HARD;
        } else {
            TheCampaignTest.settings.difficulty = DIFFICULTY_NORMAL;
        }
        return 2;
    }
    return 1;
}

Int parseCampaignTestQuit(char* args[], int num) {
    TheCampaignTest.settings.quitWhenDone = TRUE;
    return 1;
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

    // Match complete option names without case sensitivity. Each handler returns
    // the number of arguments consumed, including the option itself.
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

            parsedArgCount = params[param].parser(argv + arg, argc - arg);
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
