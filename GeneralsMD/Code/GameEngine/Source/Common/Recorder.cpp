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

#include "Common/Recorder.h"
#include "Common/AutoReplayKeeper.h"
#include "Common/EndMapSource.h"
#include "Common/ReplayFilesImpl.h"
#include "Common/ReplayMapAvailability.h"
#include "Common/LogicFrameProfiler.h"
#include "Common/file.h"
#include "Common/FileSystem.h"
#include "Common/FramePacer.h"
#include "Common/GameState.h"
#include "Common/GameUtility.h"
#include "Common/NameKeyGenerator.h"
#include "Common/PlayerList.h"
#include "Common/Player.h"
#include "Common/GlobalData.h"
#include "Common/GameEngine.h"
#include "GameClient/ClientInstance.h"
#include "GameClient/MapUtil.h"
#include "GameClient/MessageBox.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Shell.h"
#include "GameClient/GameText.h"

#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/GameMessageParser.h"
#if defined(SAGE_USE_GAMESPY)
#include "GameNetwork/GameSpy/PeerDefs.h"
#endif
#include "GameNetwork/networkutil.h"
#include "GameLogic/GameLogic.h"
#include "Common/RandomValue.h"
#include "Common/CRCDebug.h"
#include "Common/crc.h"
#include "Common/OptionPreferences.h"
#include "Common/version.h"
#include "GameLogic/ReplayTrace.h"
#include "GameLogic/ScriptEngine.h"
#include <Utility/bit_adapter.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <iostream>
#include <string>
#include <vector>

// Upload replay to NGMP storage on game end
#if defined(SAGE_USE_NGMP)
#if defined(min)
#undef min
#endif
#if defined(max)
#undef max
#endif
#include "GameNetwork/GeneralsOnline/OnlineServices_Manager.h"
class NGMPGame;
extern NGMPGame* TheNGMPGame;
#endif

constexpr const char s_genrep[] = "GENREP";
constexpr const UnsignedInt replayBufferBytes = 8192;

// A replay of a game continued from a save (Common/ReplayStart.h) begins
// with this tag instead of GENREP, so a build that does not know it refuses the file as not a replay. The
// header after the tag is the one of GENREP up to the local player index; then comes the start save section
// (replayStartSaveVersion, the start frame, in version 1 the logic random state, the save file's size, CRC and
// bytes), then the difficulty, game mode, rank points and FPS limit and the commands, as in GENREP.
// Version 2: the save holds the logic random state (GameLogic::xfer version 12),
// so the section no longer does. A retail compatible save does not hold it, so such a build writes version 1.
constexpr std::string_view saveGameReplayTag = "GENSAV";
static_assert(saveGameReplayTag.size() == sizeof(s_genrep) - 1,
              "Both replay tags have the same length, so the header offsets are the same");
// A replay of a new game on an END map carries the map file: it begins with this tag instead of GENREP (a build that
// does not know it refuses the file as not a replay); after the local player index comes the map section
// (replayMapVersion, the map file's size, CRC and bytes), then the rest as in GENREP. Playback plays on the replay's own
// map, so a replay plays when the map was changed or deleted since (the Corridors playtest of 30.12.2026: "the map
// was not found on this device").
constexpr std::string_view mapReplayTag = "GENMAP";
static_assert(mapReplayTag.size() == sizeof(s_genrep) - 1,
              "Every replay tag has the same length, so the header offsets are the same");
constexpr UnsignedInt replayMapVersion = 1;
constexpr UnsignedInt replayStartSaveVersionWithRandomState = 1;
constexpr UnsignedInt replayStartSaveVersionWithoutRandomState = 2;
#if RETAIL_COMPATIBLE_XFER_SAVE
constexpr UnsignedInt replayStartSaveVersion = replayStartSaveVersionWithRandomState;
#else
constexpr UnsignedInt replayStartSaveVersion = replayStartSaveVersionWithoutRandomState;
#endif

Int REPLAY_CRC_INTERVAL = 100;

const char* replayExtention = ".rep";
const char* lastReplayFileName =
    "00000000";  // a name the user is unlikely to ever type, but won't cause panic & confusion

// TheSuperHackers @tweak helmutbuhler 25/04/2025
// The replay header contains two time fields; startTime and endTime of type time_t.
// time_t is 32 bit wide on VC6, but on newer compilers it is 64 bit wide.
// In order to remain compatible we need to load and save time values with 32 bits.
// Note that this will overflow on January 18, 2038. @todo Upgrade to 64 bits when we break compatibility.
using replay_time_t = int32_t;

// Keep replay wide characters compatible with the retail UTF-16 layout on every platform.
using replay_wide_char_t = uint16_t;

static time_t startTime;
// The replay header offsets as constexpr constants.
constexpr UnsignedInt startTimeOffset = 6;
constexpr UnsignedInt endTimeOffset = startTimeOffset + sizeof(replay_time_t);
constexpr UnsignedInt frameCountOffset = endTimeOffset + sizeof(replay_time_t);
constexpr UnsignedInt desyncOffset = frameCountOffset + sizeof(UnsignedInt);
constexpr UnsignedInt quitEarlyOffset = desyncOffset + sizeof(Bool);
constexpr UnsignedInt disconOffset = quitEarlyOffset + sizeof(Bool);

static void writeAtOffset(File* file, Int offset, const void* data, Int dataSize) {
    UnsignedInt fileSize = file->size();
    DEBUG_ASSERTCRASH((UnsignedInt)(offset + dataSize) <= fileSize, ("writeAtOffset would exceed file size!"));
    if (file->seek(offset, File::seekMode::START) == offset) {
        file->write(data, dataSize);
    }
    MAYBE_UNUSED Int res = file->seek(fileSize, File::seekMode::START);
    (void)res;
    DEBUG_ASSERTCRASH(res == fileSize, ("Could not seek to end of file!"));
}

// The game modes a game is recorded in: a new game and a game continued
// from a save alike. A save made while a replay played back is not a game of its own.
static Bool isRecordedGameMode(GameMode gameMode) {
    // Due to the massive amount of scripts that use <local player> in GC and single player, replays have been cut for them.
    return gameMode != GAME_SHELL && gameMode != GAME_SINGLE_PLAYER && gameMode != GAME_NONE && gameMode != GAME_REPLAY;
}

// The bytes of a file (the save a replay starts from); false if it cannot be read.
static Bool readWholeFile(std::string_view path, std::vector<char>& bytes) {
    const std::string pathText(path);
    File* file = TheFileSystem->openFile(pathText.c_str(), File::READ | File::BINARY);
    if (file == nullptr) {
        return FALSE;
    }
    const Int size = file->size();
    bytes.resize(size > 0 ? static_cast<size_t>(size) : 0);
    const Bool complete = size > 0 && file->read(bytes.data(), size) == size;
    file->close();
    return complete;
}

#if defined(RTS_DEBUG)
static FILE* openStatsLogFile() {
    unsigned long bufSize = MAX_COMPUTERNAME_LENGTH + 1;
    char computerName[MAX_COMPUTERNAME_LENGTH + 1];
    if (!GetComputerName(computerName, &bufSize)) {
        strcpy(computerName, "unknown");
    }
    AsciiString statsFile = TheGlobalData->m_baseStatsDir;
    statsFile.concat(computerName);
    statsFile.concat(".txt");
    return fopen(statsFile.str(), "a+");
}
#endif

RecorderClass::CRCInfo::CRCInfo() : m_sawCRCMismatch(FALSE), m_localPlayer(0) {}

RecorderClass::CRCInfo::CRCInfo(UnsignedInt localPlayer) {
    m_sawCRCMismatch = FALSE;
    m_localPlayer = localPlayer;
}

void RecorderClass::CRCInfo::addCRC(UnsignedInt val) {
    m_data.push_back(val);
    //DEBUG_LOG(("CRCInfo::addCRC() - crc %8.8X pushes list to %d entries (full=%d)", val, m_data.size(), !m_data.empty()));
}

UnsignedInt RecorderClass::CRCInfo::readCRC() {
    if (m_data.empty()) {
        DEBUG_LOG(("CRCInfo::readCRC() - bailing, full=0, size=%d", m_data.size()));
        return 0;
    }

    UnsignedInt val = m_data.front();
    m_data.pop_front();
    //DEBUG_LOG(("CRCInfo::readCRC() - returning %8.8X, full=%d, size=%d", val, !m_data.empty(), m_data.size()));
    return val;
}
void RecorderClass::logGameStart(AsciiString options) {
    if (!m_file) {
        return;
    }

    time(&startTime);
    replay_time_t tmp = (replay_time_t)startTime;
    writeAtOffset(m_file, startTimeOffset, &tmp, sizeof(tmp));

#if defined(RTS_DEBUG)
    if (TheNetwork && TheGlobalData->m_saveStats) {
        TheFileSystem->createDirectory(TheGlobalData->m_baseStatsDir);
        FILE* logFP = openStatsLogFile();
        if (!logFP) {
            TheWritableGlobalData->m_baseStatsDir = TheGlobalData->getPath_UserData();
            logFP = openStatsLogFile();
        }
        if (logFP) {
            struct tm* t2 = localtime(&startTime);
            fprintf(logFP, "\nGame start at %s\tOptions are %s\n", asctime(t2), options.str());
            fclose(logFP);
        }
    }
#endif
}

void RecorderClass::logPlayerDisconnect(UnicodeString player, Int slot) {
    if (!m_file) {
        return;
    }

    DEBUG_ASSERTCRASH((slot >= 0) && (slot < MAX_SLOTS), ("Attempting to disconnect an invalid slot number"));
    if ((slot < 0) || (slot >= (MAX_SLOTS))) {
        return;
    }
    Bool flag = TRUE;
    Int playerSlotDisconOffset = disconOffset + slot * sizeof(Bool);
    writeAtOffset(m_file, playerSlotDisconOffset, &flag, sizeof(flag));

#if defined(RTS_DEBUG)
    if (TheGlobalData->m_saveStats) {
        FILE* logFP = openStatsLogFile();
        if (logFP) {
            time_t t;
            time(&t);
            struct tm* t2 = localtime(&t);
            fprintf(logFP, "\tPlayer %ls dropped at %s", player.str(), asctime(t2));
            fclose(logFP);
        }
    }
#endif
}

void RecorderClass::logCRCMismatch() {
    if (!m_file) {
        return;
    }

    Bool flag = TRUE;
    writeAtOffset(m_file, desyncOffset, &flag, sizeof(flag));

#if defined(RTS_DEBUG)
    if (TheGlobalData->m_saveStats) {
        m_wasDesync = TRUE;
        FILE* logFP = openStatsLogFile();
        if (logFP) {
            time_t t;
            time(&t);
            struct tm* t2 = localtime(&t);
            fprintf(logFP, "\tCRC mismatch at %s", asctime(t2));
            fclose(logFP);
        }
    }
#endif
}

void RecorderClass::logGameEnd() {
    if (!m_file) {
        return;
    }

    time_t t;
    time(&t);
    UnsignedInt frameCount = TheGameLogic->getFrame();
    replay_time_t tmp = (replay_time_t)t;
    writeAtOffset(m_file, endTimeOffset, &tmp, sizeof(tmp));
    writeAtOffset(m_file, frameCountOffset, &frameCount, sizeof(frameCount));

#if defined(RTS_DEBUG)
    if (TheNetwork && TheGlobalData->m_saveStats) {
        FILE* logFP = openStatsLogFile();
        if (logFP) {
            struct tm* t2 = localtime(&t);
            time_t duration = t - startTime;
            Int minutes = duration / 60;
            Int seconds = duration % 60;
            fprintf(logFP, "Game end at   %s(%d:%2.2d elapsed time)\n", asctime(t2), minutes, seconds);
            fclose(logFP);
        }
    }
#endif
}

void RecorderClass::cleanUpReplayFile() {
#if defined(RTS_DEBUG)
    if (TheGlobalData->m_saveStats) {
        char fname[_MAX_PATH + 1];
        strlcpy(fname, TheGlobalData->m_baseStatsDir.str(), ARRAY_SIZE(fname));
        strlcat(fname, m_fileName.str(), ARRAY_SIZE(fname));
        DEBUG_LOG(("Saving replay to %s", fname));
        AsciiString oldFname;
        oldFname.format("%s%s", getReplayDir().str(), m_fileName.str());
        CopyFile(oldFname.str(), fname, TRUE);

#ifdef DEBUG_LOGGING
        const char* logFileName = DebugGetLogFileName();
        if (logFileName[0] == '\0') {
            return;
        }

        AsciiString debugFname = fname;
        debugFname.truncateBy(3);
        debugFname.concat("txt");
        UnsignedInt fileSize = 0;
        FILE* fp = fopen(logFileName, "rb");
        if (fp) {
            fseek(fp, 0, SEEK_END);
            fileSize = ftell(fp);
            fclose(fp);
            fp = nullptr;
            DEBUG_LOG(("Log file size was %d", fileSize));
        }

        const int MAX_DEBUG_SIZE = 65536;
        if (fileSize <= MAX_DEBUG_SIZE || TheGlobalData->m_saveAllStats) {
            DEBUG_LOG(("Using CopyFile to copy %s", logFileName));
            CopyFile(logFileName, debugFname.str(), TRUE);
        } else {
            DEBUG_LOG(("manual copy of %s", logFileName));
            FILE* ifp = fopen(logFileName, "rb");
            FILE* ofp = fopen(debugFname.str(), "wb");
            if (ifp && ofp) {
                fseek(ifp, fileSize - MAX_DEBUG_SIZE, SEEK_SET);
                // std::array, not a C array.
                std::array<char, 4096> buf;
                Int len;
                while ((len = fread(buf.data(), 1, buf.size(), ifp)) > 0) {
                    fwrite(buf.data(), 1, len, ofp);
                }
                fclose(ofp);
                fclose(ifp);
                ifp = nullptr;
                ofp = nullptr;
            } else {
                if (ifp) {
                    fclose(ifp);
                }
                if (ofp) {
                    fclose(ofp);
                }
                ifp = nullptr;
                ofp = nullptr;
            }
        }
#endif  // DEBUG_LOGGING
    }
#endif
}

/**
 * The recorder object.
 */
RecorderClass* TheRecorder = nullptr;

/**
 * Constructor
 */
RecorderClass::RecorderClass() {
    m_originalGameMode = GAME_NONE;
    m_mode = RECORDERMODETYPE_RECORD;
    m_file = nullptr;
    m_fileName.clear();
    m_currentFilePosition = 0;
    m_doingAnalysis = FALSE;
    m_archiveReplays = FALSE;
    m_nextFrame = 0;
    m_wasDesync = FALSE;
    init();  // just for the heck of it.
}

/**
 * Destructor
 */
RecorderClass::~RecorderClass() {
    this->deleteReplayMap();
}

/**
 * Initialization
 * The recorder will record by default since every game will be recorded.
 * Obviously a game that is being played back will not be recorded.
 * Since the playback is done through a special interface, that interface
 * will set the recorder mode to RECORDERMODETYPE_PLAYBACK.
 */
void RecorderClass::init() {
    m_originalGameMode = GAME_NONE;
    m_mode = RECORDERMODETYPE_NONE;
    m_file = nullptr;
    m_fileName.clear();
    m_currentFilePosition = 0;
    m_gameInfo.clearSlotList();
    m_gameInfo.reset();
    if (TheGlobalData->m_pendingFile.isEmpty()) {
        m_gameInfo.setMap(TheGlobalData->m_mapName);
    } else {
        m_gameInfo.setMap(TheGlobalData->m_pendingFile);
    }
    m_gameInfo.setSeed(GetGameLogicRandomSeed());
    m_wasDesync = FALSE;
    m_doingAnalysis = FALSE;
    m_playbackFrameCount = 0;
    m_replayWideCharBytes = sizeof(replay_wide_char_t);

    OptionPreferences optionPref;
    m_archiveReplays = optionPref.getArchiveReplaysEnabled();
}

/**
 * Reset the recorder to the "initialized state."
 */
void RecorderClass::reset() {
    if (m_file != nullptr) {
        m_file->close();
        m_file = nullptr;
    }
    m_fileName.clear();

    init();
}

/**
 * update
 * Do the update for this frame.
 */
void RecorderClass::update() {
    if (m_mode == RECORDERMODETYPE_RECORD || m_mode == RECORDERMODETYPE_NONE) {
        updateRecord();
    } else if (isPlaybackMode()) {
        updatePlayback();
    }
}

/**
 * Do the update for the next frame of this playback.
 */
void RecorderClass::updatePlayback() {

    // Remove any bad commands that have been inserted by the local user that shouldn't be
    // executed during playback.
    CullBadCommandsResult result = cullBadCommands();

    // Defer queuing frame 0 replay commands while MSG_NEW_GAME is pending (#315).
    // When playback starts, MSG_NEW_GAME sits in TheCommandList. Appending frame 0 commands behind it causes
    // them to execute in processCommandList before the map script engine updates, which corrupts initial AIGroup IDs.
    // Also stop appending more commands if MSG_CLEAR_GAME_DATA is pending at match completion.
    if (result.hasClearGameDataMessage || result.hasNewGameMessage) {
        return;
    }

    if (m_nextFrame == -1) {
        // This is reached if there are no more commands to be executed.
        return;
    }
    UnsignedInt curFrame = TheGameLogic->getFrame();
    if (m_doingAnalysis) {
        curFrame = m_nextFrame;
    }

    // While there are commands to be queued up for this frame, do it.
    while (m_nextFrame == curFrame) {
        // Guard replay loop against invalidated file handle.
        // Replay teardown paths can null m_file while this frame loop is still executing.
        if (m_file == nullptr) {
            m_nextFrame = -1;
            stopPlayback();
            return;
        }
        appendNextCommand();  // append the next command to TheCommandQueue
        readNextFrame();  // Read and validate the next command's frame number for playback.
    }
}

/**
 * Stop the currently running playback. This is probably due either to the user exiting out of the playback or
 * reaching the end of the playback file.
 */
void RecorderClass::stopPlayback() {
    // -replayTrace: the replay is over.
    if (TheReplayTrace->isOn()) {
        TheReplayTrace->finish();
    }
    // -logicProfile: the summary of the replay's frames.
    TheLogicFrameProfiler.printSummary();

    // Reset playback frame state and mode on termination (#315, #325)
    m_nextFrame = -1;
    m_mode = RECORDERMODETYPE_NONE;
    if (m_file != nullptr) {
        m_file->close();
        m_file = nullptr;
    }
    m_fileName.clear();
    this->deleteReplayMap();

    if (!m_doingAnalysis) {
        TheGameLogic->exitGame();
    }
}

/**
 * Update function for recording a game. Basically all the pertinent logic commands for this frame are written out
 * to a file.
 */
void RecorderClass::updateRecord() {
    Bool needFlush = FALSE;
    static Int lastFrame = -1;
    GameMessage* msg = TheCommandList->getFirstMessage();
    while (msg != nullptr) {
        if (msg->getType() == GameMessage::MSG_NEW_GAME && isRecordedGameMode((GameMode)msg->getArgument(0)->integer)) {
            const GameMode originalGameMode = (GameMode)msg->getArgument(0)->integer;
            DEBUG_LOG(("RecorderClass::updateRecord() - original game is mode %d", originalGameMode));
            lastFrame = 0;
            GameDifficulty diff = DIFFICULTY_NORMAL;
            if (msg->getArgumentCount() >= 2) {
                diff = (GameDifficulty)msg->getArgument(1)->integer;
            }
            Int rankPoints = 0;
            if (msg->getArgumentCount() >= 3) {
                rankPoints = msg->getArgument(2)->integer;
            }
            Int maxFPS = 0;
            if (msg->getArgumentCount() >= 4) {
                maxFPS = msg->getArgument(3)->integer;
            }

            startRecording(diff, originalGameMode, rankPoints, maxFPS, ReplayStart::NewGame, {});
        } else if (msg->getType() == GameMessage::MSG_CLEAR_GAME_DATA) {
            if (m_file != nullptr) {
                lastFrame = -1;
                writeToFile(msg);
                stopRecording();
                needFlush = FALSE;
            }
            m_fileName.clear();
        } else {
            if (m_file != nullptr) {
                if ((msg->getType() > GameMessage::MSG_BEGIN_NETWORK_MESSAGES) &&
                    (msg->getType() < GameMessage::MSG_END_NETWORK_MESSAGES)) {
                    // Only write the important messages to the file.
                    writeToFile(msg);
                    needFlush = TRUE;
                }
            }
        }
        msg = msg->next();
    }

    if (needFlush) {
        DEBUG_ASSERTCRASH(m_file != nullptr, ("RecorderClass::updateRecord() - unexpected call to fflush(m_file)"));
        m_file->flush();
    }
}

/**
 * Start a new file for recording. This will always overwrite the "LastReplay.rep" file with the new one.
 * So don't call this unless you really mean it.
 */
void RecorderClass::startRecording(GameDifficulty diff,
                                   GameMode originalGameMode,
                                   Int rankPoints,
                                   Int maxFPS,
                                   ReplayStart replayStart,
                                   std::span<const char> startSave) {
    DEBUG_ASSERTCRASH(m_file == nullptr, ("Starting to record game while game is in progress."));

    reset();

    m_mode = RECORDERMODETYPE_RECORD;
    m_originalGameMode = originalGameMode;

    // The slot list (starting spots, color, alliances, etc) and the game's map.
    AsciiString theSlotList;
    Int localIndex = -1;
    AsciiString gameMapPath;
    if (TheNetwork) {
        if (TheLAN) {
            GameInfo* game = TheLAN->GetMyGame();
            DEBUG_ASSERTCRASH(game, ("Starting a LAN game with no LANGameInfo object!"));
            theSlotList = GameInfoToAsciiString(game);
            gameMapPath = game->getMap();

            for (Int i = 0; i < MAX_SLOTS; ++i) {
                if (game->getLocalIP() == game->getSlot(i)->getIP()) {
                    localIndex = i;
                    break;
                }
            }
        }
#if defined(SAGE_USE_GAMESPY)
        else {
            theSlotList = GameInfoToAsciiString(TheGameSpyGame);
            gameMapPath = TheGameSpyGame->getMap();
            localIndex = TheGameSpyGame->getLocalSlotNum();
        }
#endif
    } else {
        if (TheSkirmishGameInfo) {
            TheSkirmishGameInfo->setCRCInterval(REPLAY_CRC_INTERVAL);
            theSlotList = GameInfoToAsciiString(TheSkirmishGameInfo);
            gameMapPath = TheSkirmishGameInfo->getMap();
            DEBUG_LOG(("GameInfo String: %s", theSlotList.str()));
            localIndex = 0;
        } else {
            // single player.  format the generic (empty) slotlist
            m_gameInfo.setCRCInterval(REPLAY_CRC_INTERVAL);
            theSlotList = GameInfoToAsciiString(&m_gameInfo);
            gameMapPath = m_gameInfo.getMap();
        }
    }

    // A new game on an END map carries the map file (mapReplayTag), so the replay plays when the map is
    // changed or gone; a game continued from a save has it in the save.
    std::optional<std::string> replayMap;
    if (replayStart == ReplayStart::NewGame && MapCache::isEndMapPath(gameMapPath)) {
        const EndMapSource endMapSource;
        replayMap = endMapSource.readFile(std::string_view(gameMapPath.str(), gameMapPath.getLength()));
        if (!replayMap.has_value() || replayMap->empty()) {
            DEBUG_LOG(("RecorderClass::startRecording - the map '%s' cannot be read, the replay does not carry it",
                       gameMapPath.str()));
            replayMap.reset();
        }
    }

    if (!this->openLastReplayFile()) {
        return;
    }
    // TheSuperHackers @info the null terminator needs to be ignored to maintain retail replay file layout
    if (replayStart == ReplayStart::SaveGame) {
        m_file->write(saveGameReplayTag.data(), static_cast<Int>(saveGameReplayTag.size()));
    } else if (replayMap.has_value()) {
        m_file->write(mapReplayTag.data(), static_cast<Int>(mapReplayTag.size()));
    } else {
        m_file->writeFormat("%s", s_genrep);
    }

    //
    // save space for stats to be filled in.
    //
    // **** if this changes, change the LAN code above ****
    //
    replay_time_t time = 0;
    m_file->write(&time, sizeof(time));  // reserve space for start time
    m_file->write(&time, sizeof(time));  // reserve space for end time

    UnsignedInt frames = 0;
    m_file->write(&frames, sizeof(frames));  // reserve space for duration in frames

    Bool flag = FALSE;
    m_file->write(&flag, sizeof(flag));  // reserve space for flag (true if we desync)
    m_file->write(&flag, sizeof(flag));  // reserve space for flag (true if we quit early)
    for (Int i = 0; i < MAX_SLOTS; ++i) {
        m_file->write(&flag, sizeof(flag));  // reserve space for flag (true if player i disconnects)
    }

    // Print out the name of the replay.
    UnicodeString replayName;
    replayName = TheGameText->fetch("GUI:LastReplay");
    writeReplayUnicodeString(replayName);

    // Date and Time
    SYSTEMTIME systemTime;
    GetLocalTime(&systemTime);
    m_file->write(&systemTime, sizeof(systemTime));
    this->recordingStartTime = systemTime;
    this->recordingMapPath = TheGlobalData->m_mapName;

    // write out version info
    UnicodeString versionString = TheVersion->getUnicodeVersion();
    // The build time and the END version ("END 0.1.0 (<commit>)"): a replay names
    // the END build that recorded it. The field is a free text in EA's header, so the format stays the same.
    UnicodeString versionTimeString = TheVersion->getUnicodeReplayBuildString();
    UnsignedInt versionNumber = TheVersion->getVersionNumber();
    writeReplayUnicodeString(versionString);
    writeReplayUnicodeString(versionTimeString);
    m_file->write(&versionNumber, sizeof(versionNumber));
    m_file->write(&(TheGlobalData->m_exeCRC), sizeof(TheGlobalData->m_exeCRC));
    m_file->write(&(TheGlobalData->m_iniCRC), sizeof(TheGlobalData->m_iniCRC));

    // Number of players
    /*
	Int numPlayers = ThePlayerList->getPlayerCount();
	fwrite(&numPlayers, sizeof(numPlayers), 1, m_file);
	*/

    logGameStart(theSlotList);
    DEBUG_LOG(("RecorderClass::startRecording - theSlotList = %s", theSlotList.str()));

    // write slot list (starting spots, color, alliances, etc
    m_file->writeFormat("%s", theSlotList.str());
    m_file->writeChar("\0");

    m_file->writeFormat("%d", localIndex);
    m_file->writeChar("\0");

    if (replayStart == ReplayStart::SaveGame) {
        writeStartSave(startSave);
    } else if (replayMap.has_value()) {
        this->writeReplayMap(replayMap.value());
    }

    /*
	/// @todo fix this to use starting spots and player alliances when those are put in the game.
	for (Int i = 0; i < numPlayers; ++i) {
		Player *player = ThePlayerList->getNthPlayer(i);
		if (player == nullptr) {
			continue;
		}
		UnicodeString name = player->getPlayerDisplayName();
		fwprintf(m_file, L"%s", name.str());
		fputwc(0, m_file);
		UnicodeString faction = player->getFaction()->getFactionDisplayName();
		fwprintf(m_file, L"%s", faction.str());
		fputwc(0, m_file);
		Int color = player->getColor()->getAsInt();
		fwrite(&color, sizeof(color), 1, m_file);
		Int team = 0;
		Int startingSpot = 0;
		fwrite(&startingSpot, sizeof(Int), 1, m_file);
		fwrite(&team, sizeof(Int), 1, m_file);
	}
	*/

    // Write the game difficulty.
    m_file->write(&diff, sizeof(diff));

    // Write original game mode
    m_file->write(&originalGameMode, sizeof(originalGameMode));

    // Write rank points to add at game start
    m_file->write(&rankPoints, sizeof(rankPoints));

    // Write maxFPS chosen
    m_file->write(&maxFPS, sizeof(maxFPS));

    DEBUG_LOG(("RecorderClass::startRecording() - diff=%d, mode=%d, FPS=%d", diff, (Int)originalGameMode, maxFPS));

    /*
	// Write the map name.
	fprintf(m_file, "%s", (TheGlobalData->m_mapName).str());
	fputc(0, m_file);
	*/

    /// @todo Need to write game options when there are some to be written.
}

// A game continued from a save is recorded like a new game, its replay
// holding the save (GameState::loadGame calls this when a player loads a save, from the menu or in a game).
void RecorderClass::startRecordingFromSave(std::string_view saveFilePath) {
    const GameMode gameMode = TheGameLogic->getGameMode();
    if (!isRecordedGameMode(gameMode)) {
        return;
    }

    std::vector<char> startSave;
    if (!readWholeFile(saveFilePath, startSave)) {
        DEBUG_LOG(("RecorderClass::startRecordingFromSave - the save '%.*s' cannot be read, the game is not recorded",
                   static_cast<int>(saveFilePath.size()),
                   saveFilePath.data()));
        return;
    }

    // The difficulty and rank points the save restored; the frame rate limit stays the one the player has.
    startRecording(TheScriptEngine->getGlobalDifficulty(),
                   gameMode,
                   TheGameLogic->getRankPointsToAddAtGameStart(),
                   0,
                   ReplayStart::SaveGame,
                   startSave);
}

// The "Last Replay" file, opened for writing as m_file; false if it cannot be created.
bool RecorderClass::openLastReplayFile() {
    AsciiString filepath = getReplayDir();

    // We have to make sure the replay dir exists.
    TheFileSystem->createDirectory(filepath);

    m_fileName = getLastReplayFileName();
    m_fileName.concat(getReplayExtention());
    filepath.concat(m_fileName);
    m_file = TheFileSystem->openFile(filepath.str(), File::WRITE | File::BINARY);
    if (m_file == nullptr) {
        DEBUG_ASSERTCRASH(m_file != nullptr, ("Failed to create replay file"));
        return false;
    }
    return true;
}

// The match's replay as recorded until now, for a save (GameState::saveGame): the file's bytes (the frames before this
// one, whose commands are all written), the match's start time and map. None when no game is being recorded.
std::optional<MatchReplay> RecorderClass::getMatchReplaySoFar() {
    if (m_mode != RECORDERMODETYPE_RECORD || m_file == nullptr) {
        return std::nullopt;
    }
    m_file->flush();
    AsciiString filepath = getReplayDir();
    filepath.concat(m_fileName);
    std::vector<char> bytes;
    if (!readWholeFile(std::string_view(filepath.str(), filepath.getLength()), bytes)) {
        DEBUG_LOG(("RecorderClass::getMatchReplaySoFar - the replay '%s' cannot be read", filepath.str()));
        return std::nullopt;
    }
    MatchReplay matchReplay;
    matchReplay.bytes.assign(bytes.begin(), bytes.end());
    matchReplay.startTime = this->recordingStartTime;
    matchReplay.mapPath.assign(this->recordingMapPath.str(), this->recordingMapPath.getLength());
    return matchReplay;
}

// A game just loaded from a save that holds its match's replay: "Last Replay" is that replay, and the
// commands from the loaded frame on are recorded after it, so the replay plays the match from its start. A load
// restores the game exactly (Tests/replays/macos/README.md), so playing on through the save's frame gives the same
// CRCs. Bytes that are not a replay are recorded as a replay that starts from the save (startRecordingFromSave).
void RecorderClass::continueRecording(const MatchReplay& matchReplay, std::string_view saveFilePath) {
    const GameMode gameMode = TheGameLogic->getGameMode();
    if (!isRecordedGameMode(gameMode)) {
        return;
    }
    const std::string_view replayTag = std::string_view(matchReplay.bytes).substr(0, saveGameReplayTag.size());
    if (replayTag != std::string_view(s_genrep) && replayTag != saveGameReplayTag && replayTag != mapReplayTag) {
        DEBUG_LOG(("RecorderClass::continueRecording - the save holds no replay, it is recorded from the save"));
        this->startRecordingFromSave(saveFilePath);
        return;
    }

    DEBUG_ASSERTCRASH(m_file == nullptr, ("Starting to record game while game is in progress."));
    reset();
    m_mode = RECORDERMODETYPE_RECORD;
    m_originalGameMode = gameMode;
    if (!this->openLastReplayFile()) {
        return;
    }
    m_file->write(matchReplay.bytes.data(), static_cast<Int>(matchReplay.bytes.size()));
    m_file->flush();
    this->recordingStartTime = matchReplay.startTime;
    this->recordingMapPath = AsciiString(matchReplay.mapPath.c_str());
}

// The start save section, written right after the save was loaded: the
// logic frame (and in version 1 the logic random state) are the ones the first recorded frame starts from.
void RecorderClass::writeStartSave(std::span<const char> startSave) {
    const UnsignedInt version = replayStartSaveVersion;
    m_file->write(&version, sizeof(version));

    const UnsignedInt startFrame = TheGameLogic->getFrame();
    m_file->write(&startFrame, sizeof(startFrame));

    if (version == replayStartSaveVersionWithRandomState) {
        const RandomSeed logicRandomState = GetGameLogicRandomState();
        m_file->write(logicRandomState.data(), sizeof(logicRandomState));
    }

    const UnsignedInt saveSize = static_cast<UnsignedInt>(startSave.size());
    m_file->write(&saveSize, sizeof(saveSize));

    // A damaged save is refused before it is loaded (the save loader does not survive every damaged file).
    CRC saveCRC;
    saveCRC.computeCRC(startSave.data(), static_cast<Int>(saveSize));
    const UnsignedInt saveCRCValue = saveCRC.get();
    m_file->write(&saveCRCValue, sizeof(saveCRCValue));

    m_file->write(startSave.data(), static_cast<Int>(saveSize));
}

// The map section of a replay that carries its map (mapReplayTag).
void RecorderClass::writeReplayMap(std::string_view mapBytes) {
    const UnsignedInt version = replayMapVersion;
    m_file->write(&version, sizeof(version));

    const UnsignedInt mapSize = static_cast<UnsignedInt>(mapBytes.size());
    m_file->write(&mapSize, sizeof(mapSize));

    CRC mapCRC;
    mapCRC.computeCRC(mapBytes.data(), static_cast<Int>(mapSize));
    const UnsignedInt mapCRCValue = mapCRC.get();
    m_file->write(&mapCRCValue, sizeof(mapCRCValue));

    m_file->write(mapBytes.data(), static_cast<Int>(mapSize));
}

/**
 * This will stop the current recording session and close the file. This should always be called at the end of
 * every game.
 */
void RecorderClass::stopRecording() {
    logGameEnd();
    if (TheNetwork) {
        //if (TheLAN)
        {
            if (m_wasDesync) {
                cleanUpReplayFile();
            }
            m_wasDesync = FALSE;
        }
    }
    if (m_file != nullptr) {
        m_file->close();
        m_file = nullptr;

        if (m_archiveReplays) {
            archiveReplay(m_fileName);
        }
        if (m_mode == RECORDERMODETYPE_RECORD) {
            this->keepAutoReplay(m_fileName);
        }

        // Upload replay to NGMP storage on game end
#if defined(SAGE_USE_NGMP)
        if (TheNGMPGame != nullptr) {
            AsciiString absoluteReplayPath = getReplayDir();
            absoluteReplayPath.concat(m_fileName);
            if (!absoluteReplayPath.endsWith(getReplayExtention())) {
                absoluteReplayPath.concat(getReplayExtention());
            }

            NGMP_OnlineServicesManager::getInstance().commitReplay(absoluteReplayPath.str());
        }
#endif
    }
    m_fileName.clear();
}

/**
 * TheSuperHackers @feature Stubbjax 17/10/2025 Copy the replay file to the archive directory and rename it using the current timestamp.
 */
void RecorderClass::archiveReplay(const AsciiString& fileName) {
    SYSTEMTIME st;
    GetLocalTime(&st);

    AsciiString archiveFileName;
    // Use a standard YYYYMMDD_HHMMSS format for simplicity and to avoid conflicts.
    archiveFileName.format("%04d%02d%02d_%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    AsciiString extension = getReplayExtention();
    AsciiString sourcePath = getReplayDir();
    sourcePath.concat(fileName);

    if (!sourcePath.endsWith(extension)) {
        sourcePath.concat(extension);
    }

    AsciiString destPath = getReplayArchiveDir();
    TheFileSystem->createDirectory(destPath.str());

    destPath.concat(archiveFileName);
    destPath.concat(extension);

    if (!CopyFile(sourcePath.str(), destPath.str(), FALSE)) {
        DEBUG_LOG(("RecorderClass::archiveReplay: Failed to copy %s to %s", sourcePath.str(), destPath.str()));
    }
}

// "Last Replay" (m_fileName) stays as EA has it, the newest match; its copy is one of the auto replays of the last
// AutoReplayKeeper::keptReplayCount matches, so a new match no longer loses the one before.
void RecorderClass::keepAutoReplay(const AsciiString& fileName) {
    const AsciiString replayDirectory = getReplayDir();
    const AsciiString replayExtension = getReplayExtention();
    ReplayFilesImpl replayFilesImpl(replayDirectory.str(), replayExtension.str());
    AutoReplayKeeper autoReplayKeeper(replayFilesImpl, replayExtension.str());
    const std::string autoReplayFileName =
        autoReplayKeeper.keepReplay(std::string_view(fileName.str(), fileName.getLength()),
                                    this->recordingStartTime,
                                    std::string_view(this->recordingMapPath.str(), this->recordingMapPath.getLength()));
    if (autoReplayFileName.empty()) {
        DEBUG_LOG(("RecorderClass::keepAutoReplay: Failed to keep a copy of %s", fileName.str()));
    }
}

/**
 * Write this game message to the record file. This also writes the game message's execution frame.
 */
void RecorderClass::writeToFile(GameMessage* msg) {
    // Write the frame number for this command.
    UnsignedInt frame = TheGameLogic->getFrame();
    m_file->write(&frame, sizeof(frame));

    // Write the command type
    GameMessage::Type type = msg->getType();
    m_file->write(&type, sizeof(type));

    // Write the player index
    Int playerIndex = msg->getPlayerIndex();
    m_file->write(&playerIndex, sizeof(playerIndex));

#ifdef DEBUG_LOGGING
    AsciiString commandName = msg->getCommandAsString();
    if (type < GameMessage::MSG_BEGIN_NETWORK_MESSAGES || type > GameMessage::MSG_END_NETWORK_MESSAGES) {
        commandName.concat(" (Non-Network message!)");
    } else if (type == GameMessage::MSG_BEGIN_NETWORK_MESSAGES) {
        AsciiString tmp;
        tmp.format(" (CRC 0x%8.8X)", msg->getArgument(0)->integer);
        commandName.concat(tmp);
    }

    //DEBUG_LOG(("RecorderClass::writeToFile - Adding %s command from player %d to TheCommandList on frame %d",
    //commandName.str(), msg->getPlayerIndex(), TheGameLogic->getFrame()));
#endif  // DEBUG_LOGGING

    GameMessageParser* parser = newInstance(GameMessageParser)(msg);
    UnsignedByte numTypes = parser->getNumTypes();
    m_file->write(&numTypes, sizeof(numTypes));

    GameMessageParserArgumentType* argType = parser->getFirstArgumentType();
    while (argType != nullptr) {
        UnsignedByte type = (UnsignedByte)(argType->getType());
        m_file->write(&type, sizeof(type));

        UnsignedByte argTypeCount = (UnsignedByte)(argType->getArgCount());
        m_file->write(&argTypeCount, sizeof(argTypeCount));

        argType = argType->getNext();
    }

    const size_t argsCount = msg->getArgumentCount();

    for (size_t i = 0; i < argsCount; ++i) {
        GameMessageArgumentDataType argType = msg->getArgumentDataType(i);
        const GameMessageArgumentType* arg = msg->getArgument(i);
        writeArgument(argType, *arg);
    }

    deleteInstance(parser);
    parser = nullptr;
}

void RecorderClass::writeArgument(GameMessageArgumentDataType type, const GameMessageArgumentType arg) {

    switch (type) {

        case ARGUMENTDATATYPE_INTEGER:
            m_file->write(&(arg.integer), sizeof(arg.integer));
            break;
        case ARGUMENTDATATYPE_REAL:
            m_file->write(&(arg.real), sizeof(arg.real));
            break;
        case ARGUMENTDATATYPE_BOOLEAN:
            m_file->write(&(arg.boolean), sizeof(arg.boolean));
            break;
        case ARGUMENTDATATYPE_OBJECTID:
            m_file->write(&(arg.objectID), sizeof(arg.objectID));
            break;
        case ARGUMENTDATATYPE_DRAWABLEID:
            m_file->write(&(arg.drawableID), sizeof(arg.drawableID));
            break;
        case ARGUMENTDATATYPE_TEAMID:
            m_file->write(&(arg.teamID), sizeof(arg.teamID));
            break;
        case ARGUMENTDATATYPE_LOCATION:
            m_file->write(&(arg.location), sizeof(arg.location));
            break;
        case ARGUMENTDATATYPE_PIXEL:
            m_file->write(&(arg.pixel), sizeof(arg.pixel));
            break;
        case ARGUMENTDATATYPE_PIXELREGION:
            m_file->write(&(arg.pixelRegion), sizeof(arg.pixelRegion));
            break;
        case ARGUMENTDATATYPE_TIMESTAMP:
            m_file->write(&(arg.timestamp), sizeof(arg.timestamp));
            break;
        case ARGUMENTDATATYPE_WIDECHAR:
            writeReplayWideChar(arg.wChar);
            break;
        default:
            DEBUG_LOG(("Unknown GameMessageArgumentDataType in RecorderClass::writeArgument"));
            break;
    }
}

/**
 * Read in a replay header, for (1) populating a replay listbox or (2) starting playback.  In
 * case (2), set FILE *m_file.
 */
Bool RecorderClass::readReplayHeader(ReplayHeader& header, const AsciiString& filename, Bool forPlayback) {
    header.filename = getReplayPathForRead(filename);

    // TheSuperHackers @performance More buffered data reduces disk overhead and will improve fast forward playback
    const UnsignedInt buffersize = forPlayback ? replayBufferBytes : File::BUFFERSIZE;
    m_file = TheFileSystem->openFile(header.filename.str(), File::READ | File::BINARY, buffersize);

    if (m_file == nullptr) {
        DEBUG_LOG(("Can't open %s (%s)", header.filename.str(), filename.str()));
        return FALSE;
    }

    // Read the GENREP header.
    // The tag as a std::array, not a C array.
    // Or the GENSAV header of a replay that starts from a save.
    std::array<char, sizeof(s_genrep) - 1> tag{};
    m_file->read(tag.data(), static_cast<Int>(tag.size()));
    const std::string_view tagText(tag.data(), tag.size());
    header.startFrame = 0;
    header.startLogicRandomState.reset();
    header.startSaveSize = 0;
    header.startSaveCRC = 0;
    header.startSaveOffset = 0;
    header.carriesMap = false;
    header.mapSize = 0;
    header.mapCRC = 0;
    header.mapOffset = 0;
    if (tagText == std::string_view(s_genrep, sizeof(s_genrep) - 1)) {
        header.replayStart = ReplayStart::NewGame;
    } else if (tagText == mapReplayTag) {
        header.replayStart = ReplayStart::NewGame;
        header.carriesMap = true;
    } else if (tagText == saveGameReplayTag) {
        header.replayStart = ReplayStart::SaveGame;
    } else {
        DEBUG_LOG(("RecorderClass::readReplayHeader - replay file did not have GENREP at the start."));
        m_file->close();
        m_file = nullptr;
        return FALSE;
    }

    // read in some stats
    replay_time_t tmp;
    m_file->read(&tmp, sizeof(tmp));
    header.startTime = tmp;
    m_file->read(&tmp, sizeof(tmp));
    header.endTime = tmp;

    m_file->read(&header.frameCount, sizeof(header.frameCount));

    m_file->read(&header.desyncGame, sizeof(header.desyncGame));
    m_file->read(&header.quitEarly, sizeof(header.quitEarly));
    for (Int i = 0; i < MAX_SLOTS; ++i) {
        m_file->read(&(header.playerDiscons[i]), sizeof(Bool));
    }

    // Read legacy Unix UTF-32 replays while using fixed UTF-16 for new cross-platform replays.
    const Int wideCharOffset = m_file->seek(0, File::CURRENT);
    uint32_t firstReplayCharacter = 0;
    const Int probeBytes = m_file->read(&firstReplayCharacter, sizeof(firstReplayCharacter));
    m_file->seek(wideCharOffset, File::START);
    m_replayWideCharBytes =
        probeBytes == static_cast<Int>(sizeof(firstReplayCharacter)) && (firstReplayCharacter & 0xFFFF0000u) == 0
            ? sizeof(uint32_t)
            : sizeof(replay_wide_char_t);

    // Read the Replay Name.  We don't actually do anything with it.  Oh well.
    header.replayName = readUnicodeString();

    // Read the date and time.  We don't really do anything with this either. Oh well.
    m_file->read(&header.timeVal, sizeof(header.timeVal));

    // Read in the Version info
    header.versionString = readUnicodeString();
    header.versionTimeString = readUnicodeString();
    m_file->read(&header.versionNumber, sizeof(header.versionNumber));
    m_file->read(&header.exeCRC, sizeof(header.exeCRC));
    m_file->read(&header.iniCRC, sizeof(header.iniCRC));

    // Read in the GameInfo
    header.gameOptions = readAsciiString();
    m_gameInfo.reset();
    m_gameInfo.enterGame();
    DEBUG_LOG(("RecorderClass::readReplayHeader - GameInfo = %s", header.gameOptions.str()));
    if (!ParseAsciiStringToGameInfo(&m_gameInfo, header.gameOptions)) {
        DEBUG_LOG(("RecorderClass::readReplayHeader - replay file did not have a valid GameInfo string."));
        m_file->close();
        m_file = nullptr;
        return FALSE;
    }
    m_gameInfo.startGame(0);

    AsciiString playerIndex = readAsciiString();
    header.localPlayerIndex = atoi(playerIndex.str());
    if (header.localPlayerIndex < -1 || header.localPlayerIndex >= MAX_SLOTS) {
        DEBUG_LOG(("RecorderClass::readReplayHeader - invalid local slot number."));
        m_gameInfo.endGame();
        m_gameInfo.reset();
        m_file->close();
        m_file = nullptr;
        return FALSE;
    }
    // TheSuperHackers @bugfix bobtista 17/09/2026 Preserve the recorded local slot, including -1 for no local player.
    m_gameInfo.setLocalSlotNum(header.localPlayerIndex);
    if (header.localPlayerIndex >= 0) {
        Int localIP = m_gameInfo.getSlot(header.localPlayerIndex)->getIP();
        m_gameInfo.setLocalIP(localIP);
    }

    if (header.replayStart == ReplayStart::SaveGame && !readStartSave(header)) {
        DEBUG_LOG(("RecorderClass::readReplayHeader - the start save section is invalid."));
        m_gameInfo.endGame();
        m_gameInfo.reset();
        m_file->close();
        m_file = nullptr;
        return FALSE;
    }

    if (header.carriesMap && !this->readReplayMap(header)) {
        DEBUG_LOG(("RecorderClass::readReplayHeader - the map section is invalid."));
        m_gameInfo.endGame();
        m_gameInfo.reset();
        m_file->close();
        m_file = nullptr;
        return FALSE;
    }

    if (!forPlayback) {
        m_gameInfo.endGame();
        m_gameInfo.reset();
        m_file->close();
        m_file = nullptr;
    }

    return TRUE;
}

// The map section of a GENMAP replay (see mapReplayTag).
bool RecorderClass::readReplayMap(ReplayHeader& header) {
    UnsignedInt version = 0;
    if (m_file->read(&version, sizeof(version)) != sizeof(version) || version != replayMapVersion) {
        return false;
    }
    if (m_file->read(&header.mapSize, sizeof(header.mapSize)) != sizeof(header.mapSize)) {
        return false;
    }
    if (m_file->read(&header.mapCRC, sizeof(header.mapCRC)) != sizeof(header.mapCRC)) {
        return false;
    }
    header.mapOffset = m_file->seek(0, File::CURRENT);
    const Int fileSize = m_file->size();
    if (header.mapSize == 0 || header.mapOffset > fileSize ||
        header.mapSize > static_cast<UnsignedInt>(fileSize - header.mapOffset)) {
        return false;
    }
    const Int afterMap = header.mapOffset + static_cast<Int>(header.mapSize);
    return m_file->seek(afterMap, File::START) == afterMap;
}

// The replay's own map is the game's map: its file is written to the replay folder's Maps\<CRC> (no map list
// shows a map there, and a map of another CRC gets a folder of its own) and read into the map cache, as a map of the
// player's is. m_file is left after the map section.
bool RecorderClass::useReplayMap(const ReplayHeader& header) {
    std::string mapBytes(header.mapSize, '\0');
    const Int afterMap = header.mapOffset + static_cast<Int>(header.mapSize);
    const bool read =
        m_file->seek(header.mapOffset, File::START) == header.mapOffset &&
        m_file->read(mapBytes.data(), static_cast<Int>(header.mapSize)) == static_cast<Int>(header.mapSize);
    if (m_file->seek(afterMap, File::START) != afterMap || !read) {
        return false;
    }
    CRC mapCRC;
    mapCRC.computeCRC(mapBytes.data(), static_cast<Int>(header.mapSize));
    if (mapCRC.get() != header.mapCRC) {
        std::cerr << std::format(
                         "[GeneralsX] REPLAY_MAP the map in the replay is damaged (CRC {:08X}, expected {:08X})\n",
                         mapCRC.get(),
                         header.mapCRC)
                  << std::flush;
        return false;
    }

    const char separator = getNativePathSeparator();
    const std::string mapsFolder = std::format("{}Maps", getReplayDir().str());
    const std::string mapFolder = std::format("{}{}{:08X}", mapsFolder, separator, header.mapCRC);
    TheFileSystem->createDirectory(AsciiString(mapsFolder.c_str()));
    TheFileSystem->createDirectory(AsciiString(mapFolder.c_str()));
    const AsciiString mapPath(
        std::format("{}{}{}", mapFolder, separator, getFileName(m_gameInfo.getMap().str())).c_str());

    File* mapFile = TheFileSystem->openFile(mapPath.str(), File::WRITE | File::BINARY);
    if (mapFile == nullptr) {
        return false;
    }
    const bool written =
        mapFile->write(mapBytes.data(), static_cast<Int>(header.mapSize)) == static_cast<Int>(header.mapSize);
    mapFile->close();
    this->replayMapPath = mapPath.str();
    if (!written || TheMapCache == nullptr || TheMapCache->addMapFile(mapPath) == nullptr) {
        std::cerr << std::format("[GeneralsX] REPLAY_MAP the map of the replay cannot be used: '{}'\n", mapPath.str())
                  << std::flush;
        this->deleteReplayMap();
        return false;
    }
    std::cerr << std::format("[GeneralsX] REPLAY_MAP the replay plays on its own map '{}' (recorded as '{}')\n",
                             mapPath.str(),
                             m_gameInfo.getMap().str())
              << std::flush;
    m_gameInfo.setMap(mapPath);
    return true;
}

// The copy of the replay's map is the playback's only: it is deleted when the playback is over, its folder and the
// Maps folder too when nothing else is in them.
void RecorderClass::deleteReplayMap() {
    if (this->replayMapPath.empty()) {
        return;
    }
    const std::filesystem::path mapPath(this->replayMapPath);
    this->replayMapPath.clear();
    std::error_code errorCode;
    std::filesystem::remove(mapPath, errorCode);
    if (errorCode) {
        std::cerr << std::format("[GeneralsX] REPLAY_MAP the map of the replay cannot be deleted: '{}'\n",
                                 mapPath.string())
                  << std::flush;
        return;
    }
    const std::filesystem::path mapFolder = mapPath.parent_path();
    if (std::filesystem::is_empty(mapFolder, errorCode) && !errorCode) {
        std::filesystem::remove(mapFolder, errorCode);
    }
    const std::filesystem::path mapsFolder = mapFolder.parent_path();
    if (std::filesystem::is_empty(mapsFolder, errorCode) && !errorCode) {
        std::filesystem::remove(mapsFolder, errorCode);
    }
}

// The start save section of a GENSAV replay (see saveGameReplayTag).
Bool RecorderClass::readStartSave(ReplayHeader& header) {
    UnsignedInt version = 0;
    if (m_file->read(&version, sizeof(version)) != sizeof(version) || version < replayStartSaveVersionWithRandomState ||
        version > replayStartSaveVersionWithoutRandomState) {
        return FALSE;
    }
    if (m_file->read(&header.startFrame, sizeof(header.startFrame)) != sizeof(header.startFrame)) {
        return FALSE;
    }
    if (version == replayStartSaveVersionWithRandomState) {
        RandomSeed logicRandomState;
        if (m_file->read(logicRandomState.data(), sizeof(logicRandomState)) != sizeof(logicRandomState)) {
            return FALSE;
        }
        header.startLogicRandomState = logicRandomState;
    }
    if (m_file->read(&header.startSaveSize, sizeof(header.startSaveSize)) != sizeof(header.startSaveSize)) {
        return FALSE;
    }
    if (m_file->read(&header.startSaveCRC, sizeof(header.startSaveCRC)) != sizeof(header.startSaveCRC)) {
        return FALSE;
    }
    header.startSaveOffset = m_file->seek(0, File::CURRENT);
    const Int fileSize = m_file->size();
    if (header.startSaveSize == 0 || header.startSaveOffset > fileSize ||
        header.startSaveSize > static_cast<UnsignedInt>(fileSize - header.startSaveOffset)) {
        return FALSE;
    }
    const Int afterSave = header.startSaveOffset + static_cast<Int>(header.startSaveSize);
    return m_file->seek(afterSave, File::START) == afterSave;
}

Bool RecorderClass::simulateReplay(AsciiString filename) {
    Bool success = playbackFile(filename);
    if (success) {
        m_mode = RECORDERMODETYPE_SIMULATION_PLAYBACK;
    }
    return success;
}

#if defined(RTS_DEBUG)
Bool RecorderClass::analyzeReplay(AsciiString filename) {
    m_doingAnalysis = TRUE;
    return playbackFile(filename);
}

#endif

Bool RecorderClass::isPlaybackInProgress() const {
    return isPlaybackMode() && m_nextFrame != -1;
}

AsciiString RecorderClass::getCurrentReplayFilename() {
    if (isPlaybackMode()) {
        return m_currentReplayFilename;
    }
    return AsciiString::TheEmptyString;
}

Bool RecorderClass::sawCRCMismatch() const {
    return m_crcInfo.sawCRCMismatch();
}

void RecorderClass::handleCRCMessage(UnsignedInt newCRC, Int playerIndex, Bool fromPlayback) {
    if (fromPlayback) {
        //DEBUG_LOG(("RecorderClass::handleCRCMessage() - Adding CRC of %X from %d to m_crcInfo", newCRC, playerIndex));
        m_crcInfo.addCRC(newCRC);
        return;
    }

    Int localPlayerIndex = m_crcInfo.getLocalPlayer();
    const Player* p = ThePlayerList->getNthPlayer(playerIndex);
    const Bool isLocalPlayer = !p || ThePlayerList->getSlotIndex(playerIndex) == localPlayerIndex;
    if (isLocalPlayer) {
        UnsignedInt playbackCRC = m_crcInfo.readCRC();
        // TheSuperHackers @info helmutbuhler 03/04/2025
        // Note: We subtract the queue size from the frame number. This way we calculate the correct frame
        // the mismatch first happened in case the NetCRCInterval is set to 1 during the game.
        const UnsignedInt mismatchFrame = (TheGameLogic->getFrame() > m_crcInfo.GetQueueSize())
                                              ? (TheGameLogic->getFrame() - m_crcInfo.GetQueueSize() - 1)
                                              : 0;

        // Emit Frame 100 CRC checkpoint in headless mode regardless of match/mismatch.
        if (TheGlobalData && TheGlobalData->m_headless && mismatchFrame == 100) {
            fprintf(stderr,
                    "[GeneralsX] REPLAY_CRC_CHECKPOINT frame=%u inGame=0x%08X replay=0x%08X\n",
                    mismatchFrame,
                    playbackCRC,
                    newCRC);
            fflush(stderr);
        }

        // Log every compared CRC in headless mode, so replay tests can
        // count the compares and the CRC sequences of two platforms can be diffed.
        if (TheGlobalData && TheGlobalData->m_headless && mismatchFrame > 0) {
            fprintf(stderr,
                    "[GeneralsX] REPLAY_CRC_COMPARE frame=%u inGame=0x%08X replay=0x%08X %s\n",
                    mismatchFrame,
                    playbackCRC,
                    newCRC,
                    newCRC == playbackCRC ? "match" : "MISMATCH");
            fflush(stderr);
        }

        // -replayTrace: a "crc" line.
        if (TheReplayTrace->isOn() && mismatchFrame > 0) {
            TheReplayTrace->crcCompared(mismatchFrame, playbackCRC, newCRC);
        }

        // Require mismatchFrame > 0 to report desync (#315).
        // Frame 0 CRC compares uninitialized pre-simulation state where subtle mode differences
        // (e.g. GAME_SKIRMISH vs GAME_REPLAY AIGroup allocation order) cause false positive mismatches.
        if (mismatchFrame > 0 && newCRC != playbackCRC && !m_crcInfo.sawCRCMismatch()) {
            if (TheDebugIgnoreReplaySyncErrors) {
                DEBUG_LOG(("Replay CRC mismatch ignored\nInGame:%8.8X Replay:%8.8X\nFrame:%d",
                           playbackCRC,
                           newCRC,
                           mismatchFrame));
                printf("CRC Mismatch in Frame %d (ignored) InGame:%8.8X Replay:%8.8X\n",
                       mismatchFrame,
                       playbackCRC,
                       newCRC);
                return;
            }

            //Kris: Patch 1.01 November 10, 2003 (integrated changes from Matt Campbell)
            // Since we don't seem to have any *visible* desyncs when replaying games, but get this warning
            // virtually every replay, the assumption is our CRC checking is faulty.  Since we're at the
            // tail end of patch season, let's just disable the message, and hope the users believe the
            // problem is fixed. -MDC 3/20/2003
            //
            // TheSuperHackers @tweak helmutbuhler 03/04/2025
            // More than 20 years later, but finally fixed and re-enabled!
            // Replay CRC failures are not live multiplayer connection failures.
            TheInGameUI->messageNoFormat(TheGameText->FETCH_OR_SUBSTITUTE(
                "GUI:ReplayCRCMismatch",
                L"This replay is out of sync with the recorded game. Playback may no longer match the original."));

            // Now also prints a UI message for it.
            const UnicodeString mismatchDetailsStr =
                TheGameText->FETCH_OR_SUBSTITUTE("GUI:CRCMismatchDetails", L"InGame:%8.8X Replay:%8.8X Frame:%d");
            TheInGameUI->message(mismatchDetailsStr, playbackCRC, newCRC, mismatchFrame);

            DEBUG_LOG(("Replay has gone out of sync!\nInGame:%8.8X Replay:%8.8X\nFrame:%d",
                       playbackCRC,
                       newCRC,
                       mismatchFrame));

            // Print detailed mismatch info for headless replay diagnostics; distinguishes game-state desync from map-not-found failures.
            // Print Mismatch in case we are simulating replays from console.
            printf("CRC Mismatch in Frame %d\n", mismatchFrame);
            fprintf(stderr,
                    "[GeneralsX] REPLAY_CRC_MISMATCH frame=%u inGame=0x%08X replay=0x%08X\n",
                    mismatchFrame,
                    playbackCRC,
                    newCRC);
            fprintf(stderr, "[GeneralsX] This replay is incompatible with the current map/game-code state.\n");
            fflush(stderr);
#if DEEP_CRC_TO_MEMORY
            TheGameLogic->writeCRCBuffersToDisk(mismatchFrame);
#endif

            // TheSuperHackers @tweak Pause the game on mismatch.
            // But not when a window with focus is opened, because that can make resuming difficult.
            if (TheWindowManager->winGetFocus() == nullptr) {
                Bool pause = TRUE;
                Bool pauseMusic = FALSE;
                Bool pauseInput = FALSE;
                TheGameLogic->setGamePaused(pause, pauseMusic, pauseInput);

                // Mark this mismatch as seen when we had the chance to pause once.
                m_crcInfo.setSawCRCMismatch();
            }
        }
        return;
    }

    //DEBUG_LOG(("RecorderClass::handleCRCMessage() - Skipping CRC of %8.8X from %d (our index is %d)", newCRC, playerIndex, localPlayerIndex));
}

/**
 * Returns true if this version of the file is the same as our version of the game
 */
Bool RecorderClass::replayMatchesGameVersion(AsciiString filename) {
    ReplayHeader header;
    if (readReplayHeader(header, filename, TRUE)) {
        return replayMatchesGameVersion(header);
    }
    return FALSE;
}

Bool RecorderClass::replayMatchesGameVersion(const ReplayHeader& header) {
    // TheSuperHackers @fix No longer checks the build time here to prevent incorrect Replay playback incompatibility messages when the Replay playback would actually be technically compatible.
    if (header.versionString != TheVersion->getUnicodeVersion()) {
        return false;
    }
    if (header.versionNumber != TheVersion->getVersionNumber()) {
        return false;
    }
    if (header.exeCRC != TheGlobalData->m_exeCRC) {
        return false;
    }
    if (header.iniCRC != TheGlobalData->m_iniCRC) {
        return false;
    }
    return true;
}

static void showQueuedReplayLoadFailure() {
    UnicodeString title = TheGameText->FETCH_OR_SUBSTITUTE("GUI:ReplayLoadFailedTitle", L"REPLAY CANNOT BE LOADED");
    UnicodeString body =
        TheGameText->FETCH_OR_SUBSTITUTE("GUI:ReplayLoadFailed", L"The replay file could not be opened or is invalid.");

    MessageBoxOk(title, body, nullptr);
}

static void showQueuedReplayMapNotFound() {
    UnicodeString title = TheGameText->FETCH_OR_SUBSTITUTE("GUI:ReplayMapNotFoundTitle", L"MAP NOT FOUND");
    UnicodeString body =
        TheGameText->FETCH_OR_SUBSTITUTE("GUI:ReplayMapNotFound",
                                         L"This replay cannot be loaded because the map was not found on this device.");

    MessageBoxOk(title, body, nullptr);
}

/**
 * Play the replay requested on startup, after the shell has been initialized
 */
void RecorderClass::loadQueuedReplay() {
    const AsciiString filename = TheGlobalData->m_loadReplayGame;
    TheWritableGlobalData->m_loadReplayGame.clear();

    ReplayHeader header;
    if (!readReplayHeader(header, filename, FALSE)) {
        DEBUG_LOG(("Replay '%s' could not be read", filename.str()));
        showQueuedReplayLoadFailure();
        return;
    }

    // A replay whose map is missing starts a game that cannot load, so reject it here instead
    ReplayGameInfo gameInfo;
    if (!ParseAsciiStringToGameInfo(&gameInfo, header.gameOptions)) {
        DEBUG_LOG(("Replay '%s' contains invalid game options", filename.str()));
        showQueuedReplayLoadFailure();
        return;
    }

    // A replay that carries its map or starts from a save (the save holds the map) has it.
    const ReplayMapAvailability replayMapAvailability;
    const MapMetaData* mapOnDevice = TheMapCache != nullptr ? TheMapCache->findMap(gameInfo.getMap()) : nullptr;
    if (!replayMapAvailability.hasMap(header, mapOnDevice)) {
        DEBUG_LOG(("Replay '%s' requires unavailable map '%s'", filename.str(), gameInfo.getMap().str()));
        showQueuedReplayMapNotFound();
        return;
    }

    if (!playbackFile(filename)) {
        DEBUG_LOG(("Failed to play replay '%s'", filename.str()));
        showQueuedReplayLoadFailure();
    }
}

/**
 * Start playback of the file. Return true or false depending on if the file is
 * a valid replay file or not.
 */
Bool RecorderClass::playbackFile(AsciiString filename) {
    if (!m_doingAnalysis) {
        if (TheGameLogic->isInGame()) {
            TheGameLogic->clearGameData();
        }
    }

    ReplayHeader header;
    Bool success = readReplayHeader(header, filename, TRUE);
    if (!success) {
        return FALSE;
    }

    if (header.carriesMap && !this->useReplayMap(header)) {
        m_gameInfo.endGame();
        m_gameInfo.reset();
        m_file->close();
        m_file = nullptr;
        return FALSE;
    }

    // A replay that starts from a save: the save is loaded first, as a
    // player loads it from the main menu; m_file is then open again after the save.
    if (header.replayStart == ReplayStart::SaveGame && !m_doingAnalysis && !loadStartSave(header, filename)) {
        this->deleteReplayMap();
        return FALSE;
    }

#ifdef DEBUG_CRASHING
    Bool versionStringDiff = header.versionString != TheVersion->getUnicodeVersion();
    Bool versionTimeStringDiff = header.versionTimeString != TheVersion->getUnicodeReplayBuildString();
    Bool versionNumberDiff = header.versionNumber != TheVersion->getVersionNumber();
    Bool exeCRCDiff = header.exeCRC != TheGlobalData->m_exeCRC;
    Bool exeDifferent = versionStringDiff || versionTimeStringDiff || versionNumberDiff || exeCRCDiff;
    Bool iniDifferent = header.iniCRC != TheGlobalData->m_iniCRC;

    AsciiString debugString;
    AsciiString tempStr;
    if (exeDifferent) {
        // TheSuperHackers @fix helmutbuhler 05/05/2025 No longer attempts to print unicode as ascii
        // via a call to AsciiString::format with %ls format. It does not work with non-ascii characters.
        UnicodeString tempStrWide;
        debugString = "EXE is different:\n";
        if (versionStringDiff) {
            tempStrWide.format(L"   Version [%s] vs [%s]\n",
                               TheVersion->getUnicodeVersion().str(),
                               header.versionString.str());
            tempStr.translate(tempStrWide);
            debugString.concat(tempStr);
        }
        if (versionTimeStringDiff) {
            tempStrWide.format(L"   Build Time [%s] vs [%s]\n",
                               TheVersion->getUnicodeReplayBuildString().str(),
                               header.versionTimeString.str());
            tempStr.translate(tempStrWide);
            debugString.concat(tempStr);
        }
        if (versionNumberDiff) {
            tempStr.format("   Version Number %8.8X vs %8.8X\n", TheVersion->getVersionNumber(), header.versionNumber);
            debugString.concat(tempStr);
        }
        if (exeCRCDiff) {
            tempStr.format("   CRC %8.8X vs %8.8X\n", TheGlobalData->m_exeCRC, header.exeCRC);
            debugString.concat(tempStr);
        }
    }
    if (iniDifferent) {
        debugString.concat("INIs are different:\n");
        tempStr.format("   CRC %8.8X vs %8.8X\n", TheGlobalData->m_iniCRC, header.iniCRC);
        debugString.concat(tempStr);
    }
    DEBUG_ASSERTCRASH(!exeDifferent && !iniDifferent, (debugString.str()));
#endif

#ifdef DEBUG_LOGGING
    if (header.localPlayerIndex >= 0) {
        DEBUG_LOG(("Local player is %ls (slot %d, IP %8.8X)",
                   m_gameInfo.getSlot(header.localPlayerIndex)->getName().str(),
                   header.localPlayerIndex,
                   m_gameInfo.getSlot(header.localPlayerIndex)->getIP()));
    }
#endif

    REPLAY_CRC_INTERVAL = m_gameInfo.getCRCInterval();

    Int difficulty = 0;
    m_file->read(&difficulty, sizeof(difficulty));

    m_file->read(&m_originalGameMode, sizeof(m_originalGameMode));

    m_crcInfo = CRCInfo(header.localPlayerIndex);
    DEBUG_LOG(("Player index is %d, replay CRC interval is %d", m_crcInfo.getLocalPlayer(), REPLAY_CRC_INTERVAL));

    Int rankPoints = 0;
    m_file->read(&rankPoints, sizeof(rankPoints));

    Int maxFPS = 0;
    m_file->read(&maxFPS, sizeof(maxFPS));

    DEBUG_LOG(("RecorderClass::playbackFile() - original game was mode %d", m_originalGameMode));

    // TheSuperHackers @fix helmutbuhler 03/04/2025
    // In case we restart a replay, we need to clear the command list.
    // Otherwise a crc message remains and messes up the crc calculation on the restarted replay.
    TheCommandList->reset();

    // The commands of a replay that starts from a save begin at its start frame.
    m_nextFrame = header.startFrame;
    readNextFrame();
    // readNextFrame() closes m_file via stopPlayback() if the first frame cannot be read.
    if (m_file == nullptr) {
        return FALSE;
    }

    if (header.replayStart == ReplayStart::NewGame) {
        TheWritableGlobalData->m_pendingFile = m_gameInfo.getMap();
    }

    // send a message to the logic for a new game
    if (!m_doingAnalysis && header.replayStart == ReplayStart::NewGame) {
        // TheSuperHackers @info helmutbuhler 13/04/2025
        // We send the New Game message here directly to the command list and bypass the TheMessageStream.
        // That's ok because Multiplayer is disabled during replay playback and is actually required
        // during replay simulation because we don't update TheMessageStream during simulation.
        GameMessage* msg = newInstance(GameMessage)(GameMessage::MSG_NEW_GAME);
        msg->appendIntegerArgument(GAME_REPLAY);
        msg->appendIntegerArgument(difficulty);
        msg->appendIntegerArgument(rankPoints);
        if (maxFPS != 0) {
            msg->appendIntegerArgument(maxFPS);
        }
        TheCommandList->appendMessage(msg);
        InitRandom(m_gameInfo.getSeed());
    }

    // TheSuperHackers @bugfix bobtista 25/07/2026 Enter playback mode only once the playback is ready.
    // Previously a failed open left the recorder in playback mode with a NULL m_file, and the next
    // update dereferenced it, for example when the replay is deleted during the version mismatch prompt.
    m_mode = RECORDERMODETYPE_PLAYBACK;

    m_currentReplayFilename = filename;
    m_playbackFrameCount = header.frameCount;

    if (header.replayStart == ReplayStart::SaveGame && !m_doingAnalysis) {
        enterPlaybackOfLoadedGame(header);
    }
    return TRUE;
}

// The save a replay starts from is written to a file of its own and loaded as
// a player loads a save from the main menu (PopupSaveLoad.cpp doLoadGame), so the game is set up exactly as the
// recorded one was. Loading resets the engine and with it this recorder, so the replay is read again after it.
Bool RecorderClass::loadStartSave(const ReplayHeader& header, const AsciiString& filename) {
    TheFileSystem->createDirectory(TheGameState->getSaveDirectory());
    AsciiString saveFileName = getLastReplayFileName();
    saveFileName.concat("_ReplayStart.tmp");
    const AsciiString saveFilePath = TheGameState->getFilePathInSaveDirectory(saveFileName);

    const Bool extracted = extractStartSave(header, saveFilePath);
    m_gameInfo.endGame();
    m_gameInfo.reset();
    m_file->close();
    m_file = nullptr;
    if (!extracted) {
        DeleteFile(saveFilePath.str());
        return FALSE;
    }

    TheGameLogic->prepareNewGame(GAME_SINGLE_PLAYER, DIFFICULTY_NORMAL, 0);

    AvailableGameInfo availableGameInfo;
    availableGameInfo.filename = saveFilePath;
    availableGameInfo.saveGameInfo.saveFileType = SaveFileType::normal;
    availableGameInfo.next = nullptr;
    availableGameInfo.prev = nullptr;
    const SaveCode saveCode = TheGameState->loadGame(availableGameInfo, LoadGamePurpose::ReplayPlayback);
    DeleteFile(saveFilePath.str());

    if (saveCode != SC_OK || !TheGameLogic->isInGame() || TheGameLogic->getFrame() != header.startFrame) {
        fprintf(stderr,
                "[GeneralsX] REPLAY_START_SAVE the save of replay '%s' did not load (code %d, frame %u, expected %u)\n",
                filename.str(),
                static_cast<int>(saveCode),
                TheGameLogic->getFrame(),
                header.startFrame);
        fflush(stderr);
        abandonStartSaveLoad();
        return FALSE;
    }

    ReplayHeader reopenedHeader;
    if (!readReplayHeader(reopenedHeader, filename, TRUE) || reopenedHeader.replayStart != ReplayStart::SaveGame) {
        abandonStartSaveLoad();
        return FALSE;
    }
    return TRUE;
}

Bool RecorderClass::extractStartSave(const ReplayHeader& header, const AsciiString& saveFilePath) {
    if (m_file->seek(header.startSaveOffset, File::START) != header.startSaveOffset) {
        return FALSE;
    }
    File* saveFile = TheFileSystem->openFile(saveFilePath.str(), File::WRITE | File::BINARY);
    if (saveFile == nullptr) {
        return FALSE;
    }
    std::array<char, replayBufferBytes> buffer;
    UnsignedInt bytesLeft = header.startSaveSize;
    CRC saveCRC;
    Bool complete = TRUE;
    while (bytesLeft > 0 && complete) {
        const Int chunkBytes =
            static_cast<Int>(std::min<UnsignedInt>(bytesLeft, static_cast<UnsignedInt>(buffer.size())));
        complete = m_file->read(buffer.data(), chunkBytes) == chunkBytes &&
                   saveFile->write(buffer.data(), chunkBytes) == chunkBytes;
        saveCRC.computeCRC(buffer.data(), chunkBytes);
        bytesLeft -= static_cast<UnsignedInt>(chunkBytes);
    }
    saveFile->close();
    if (complete && saveCRC.get() != header.startSaveCRC) {
        fprintf(stderr,
                "[GeneralsX] REPLAY_START_SAVE the save in the replay is damaged (CRC %08X, expected %08X)\n",
                saveCRC.get(),
                header.startSaveCRC);
        fflush(stderr);
        return FALSE;
    }
    return complete;
}

// As PopupSaveLoad.cpp leaves a load that failed.
void RecorderClass::abandonStartSaveLoad() {
    if (TheGameLogic->isInGame()) {
        TheGameLogic->clearGameData(FALSE);
    }
    TheGameEngine->reset();
    if (!TheGlobalData->m_headless) {
        TheShell->showShell(TRUE);
    }
}

// The loaded game is the recorded skirmish; from here on it plays back as GameLogic::startNewGame starts a
// replay: replay mode, the observer as the local player, the replay controls, the replay's logic speed.
void RecorderClass::enterPlaybackOfLoadedGame(const ReplayHeader& header) {
    // A save of version 1 of the start section did not hold the logic random state: the recorded game's is restored.
    if (header.startLogicRandomState.has_value()) {
        SetGameLogicRandomState(header.startLogicRandomState.value());
    }

    TheGameLogic->setGameMode(GAME_REPLAY);
    Player* observerPlayer = ThePlayerList->findPlayerWithNameKey(TheNameKeyGenerator->nameToKey("ReplayObserver"));
    if (observerPlayer != nullptr) {
        rts::changeLocalPlayer(observerPlayer);
    }
    initControls();

    TheFramePacer->setLogicTimeScaleFps(LOGICFRAMES_PER_SECOND);
    TheFramePacer->enableLogicTimeScale(LOGICFRAMES_PER_SECOND < TheFramePacer->getFramesPerSecondLimit());

    // -replayTrace: the trace starts with the loaded game (GameLogic::startNewGame starts it for a new one).
    if (TheGlobalData->m_replayTraceOptions.file.isNotEmpty()) {
        TheReplayTrace->start();
        TheReplayTrace->gameLoaded();
    }

    if (TheInGameUI != nullptr && TheGameText != nullptr) {
        TheInGameUI->messageNoFormat(
            TheGameText->FETCH_OR_SUBSTITUTE("GUI:FastForwardInstructions", L"Press F to toggle Fast Forward"));
    }
}

/**
 * Read a unicode string from the current file position. The string is assumed to be 0-terminated.
 */
UnicodeString RecorderClass::readUnicodeString() {
    WideChar str[1024] = L"";
    Int index = 0;

    while (index < static_cast<Int>(ARRAY_SIZE(str) - 1)) {
        const Int c = readReplayWideChar();
        if (c == EOF || c == 0) {
            break;
        }
        str[index++] = static_cast<WideChar>(c);
    }
    str[index] = L'\0';

    UnicodeString retval(str);
    return retval;
}

Int RecorderClass::readReplayWideChar() {
    uint32_t value = 0;
    if (m_file->read(&value, m_replayWideCharBytes) != static_cast<Int>(m_replayWideCharBytes)) {
        return EOF;
    }
    return static_cast<Int>(value);
}

void RecorderClass::writeReplayUnicodeString(const UnicodeString& value) {
    const WideChar* character = value.str();
    while (*character != L'\0') {
        writeReplayWideChar(*character++);
    }
    writeReplayWideChar(L'\0');
}

void RecorderClass::writeReplayWideChar(WideChar value) {
    const replay_wide_char_t character = static_cast<replay_wide_char_t>(value);
    m_file->write(&character, sizeof(character));
}

/**
 * Read an ascii string from the current file position. The string is assumed to be 0-terminated.
 */
AsciiString RecorderClass::readAsciiString() {
    char str[1024] = "";
    Int index = 0;

    Int c = m_file->readChar();
    if (c == EOF) {
        str[index] = 0;
    }
    str[index] = c;

    while (index < 1024 && str[index] != 0) {
        ++index;
        Int c = m_file->readChar();
        if (c == EOF) {
            str[index] = 0;
            break;
        }
        str[index] = c;
    }
    str[1023] = '\0';

    AsciiString retval(str);
    return retval;
}

/**
 * Read the frame number for the next command in the playback file. If the end of the file is reached, the playback
 * is stopped and the next frame is said to be -1.
 */
void RecorderClass::readNextFrame() {
    // Prevent null dereference when playback file was closed asynchronously.
    if (m_file == nullptr) {
        m_nextFrame = -1;
        stopPlayback();
        return;
    }
    const UnsignedInt curFrame = m_nextFrame;

    Int bytesRead = m_file->read(&m_nextFrame, sizeof(m_nextFrame));
    if (bytesRead == sizeof(m_nextFrame)) {
        // TheSuperHackers @bugfix Check whether the next frame value is within a reasonable range
        // to avoid prolonging playback due to potentially corrupted data.
        const bool isInValidRange = m_nextFrame >= curFrame && m_nextFrame < curFrame + 3600 * LOGICFRAMES_PER_SECOND;
        if (!isInValidRange) {
            if (m_doingAnalysis) {
                return;
            }

            DEBUG_LOG(("RecorderClass::readNextFrame - current frame %d, next frame %d is in unexpected distance",
                       TheGameLogic->getFrame(),
                       m_nextFrame));
            m_nextFrame = -1;
            stopPlayback();
        }
    } else {
        DEBUG_LOG(("RecorderClass::readNextFrame - read failed on frame %d", TheGameLogic->getFrame()));
        m_nextFrame = -1;
        stopPlayback();
    }
}

/**
 * This reads the next command from the replay file and appends it to TheCommandList.
 */
void RecorderClass::appendNextCommand() {
    // Prevent null dereference when playback file was closed asynchronously.
    if (m_file == nullptr) {
        m_nextFrame = -1;
        stopPlayback();
        return;
    }

    GameMessage::Type type;
    Int bytesRead = m_file->read(&type, sizeof(type));
    if (bytesRead != sizeof(type)) {
        DEBUG_LOG(
            ("RecorderClass::appendNextCommand - read failed on frame %d", m_nextFrame /*TheGameLogic->getFrame()*/));
        return;
    }

    GameMessage* msg = newInstance(GameMessage)(type);

#ifdef DEBUG_LOGGING
    AsciiString commandName = msg->getCommandAsString();
    if (type < GameMessage::MSG_BEGIN_NETWORK_MESSAGES || type > GameMessage::MSG_END_NETWORK_MESSAGES) {
        commandName.concat(" (Non-Network message!)");
    } else if (type == GameMessage::MSG_BEGIN_NETWORK_MESSAGES) {
        commandName.concat(" (CRC message!)");
    }
#endif  // DEBUG_LOGGING

    Int playerIndex = -1;
    m_file->read(&playerIndex, sizeof(playerIndex));
    msg->friend_setPlayerIndex(playerIndex);

    // don't debug log this if we're debugging sync errors, as it will cause diff problems between a game and it's replay...
#ifdef DEBUG_LOGGING
    Bool logCommand = true;
#ifdef DEBUG_CRC
    if (!m_doingAnalysis) {
        logCommand = false;
    }
#endif
    if (logCommand) {
        DEBUG_LOG(("RecorderClass::appendNextCommand - Adding %s command from player %d to TheCommandList on frame %d",
                   commandName.str(),
                   (type == GameMessage::MSG_BEGIN_NETWORK_MESSAGES) ? 0 : msg->getPlayerIndex(),
                   m_nextFrame /*TheGameLogic->getFrame()*/));
    }
#endif

    UnsignedByte numTypes = 0;
    Int totalArgs = 0;
    m_file->read(&numTypes, sizeof(numTypes));

    GameMessageParser* parser = newInstance(GameMessageParser)();
    for (UnsignedByte i = 0; i < numTypes; ++i) {
        UnsignedByte type = (UnsignedByte)ARGUMENTDATATYPE_UNKNOWN;
        m_file->read(&type, sizeof(type));
        UnsignedByte numArgs = 0;
        m_file->read(&numArgs, sizeof(numArgs));
        parser->addArgType((GameMessageArgumentDataType)type, numArgs);
        totalArgs += numArgs;
    }

    GameMessageParserArgumentType* parserArgType = parser->getFirstArgumentType();
    GameMessageArgumentDataType lasttype = ARGUMENTDATATYPE_UNKNOWN;
    Int argsLeftForType = 0;
    if (parserArgType != nullptr) {
        lasttype = parserArgType->getType();
        argsLeftForType = parserArgType->getArgCount();
    }
    for (Int j = 0; j < totalArgs; ++j) {
        readArgument(lasttype, msg);

        --argsLeftForType;
        if (argsLeftForType == 0) {
            DEBUG_ASSERTCRASH(parserArgType != nullptr, ("parserArgType was null when it shouldn't have been."));
            if (parserArgType == nullptr) {
                return;
            }

            parserArgType = parserArgType->getNext();
            // parserArgType is allowed to be null here, this is the case if there are no more arguments.
            if (parserArgType != nullptr) {
                argsLeftForType = parserArgType->getArgCount();
                lasttype = parserArgType->getType();
            }
        }
    }

    if (type != GameMessage::MSG_BEGIN_NETWORK_MESSAGES && type != GameMessage::MSG_CLEAR_GAME_DATA &&
        !m_doingAnalysis) {
        TheCommandList->appendMessage(msg);
    } else {
        deleteInstance(msg);
        msg = nullptr;
    }

    deleteInstance(parser);
    parser = nullptr;
}

void RecorderClass::readArgument(GameMessageArgumentDataType type, GameMessage* msg) {
    switch (type) {
        case ARGUMENTDATATYPE_INTEGER: {
            Int theint;
            m_file->read(&theint, sizeof(theint));
            msg->appendIntegerArgument(theint);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Integer argument: %d (%8.8X)", theint, theint));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_REAL: {
            Real thereal;
            m_file->read(&thereal, sizeof(thereal));
            msg->appendRealArgument(thereal);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Real argument: %g (%8.8X)", thereal, std::bit_cast<int>(thereal)));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_BOOLEAN: {
            Bool thebool;
            m_file->read(&thebool, sizeof(thebool));
            msg->appendBooleanArgument(thebool);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Bool argument: %d", thebool));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_OBJECTID: {
            ObjectID theid;
            m_file->read(&theid, sizeof(theid));
            msg->appendObjectIDArgument(theid);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Object ID argument: %d", theid));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_DRAWABLEID: {
            DrawableID theid;
            m_file->read(&theid, sizeof(theid));
            msg->appendDrawableIDArgument(theid);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Drawable ID argument: %d", theid));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_TEAMID: {
            UnsignedInt theid;
            m_file->read(&theid, sizeof(theid));
            msg->appendTeamIDArgument(theid);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Team ID argument: %d", theid));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_LOCATION: {
            Coord3D loc;
            m_file->read(&loc, sizeof(loc));
            msg->appendLocationArgument(loc);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Coord3D argument: %g %g %g (%8.8X %8.8X %8.8X)",
                           loc.x,
                           loc.y,
                           loc.z,
                           std::bit_cast<int>(loc.x),
                           std::bit_cast<int>(loc.y),
                           std::bit_cast<int>(loc.z)));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_PIXEL: {
            ICoord2D pixel;
            m_file->read(&pixel, sizeof(pixel));
            msg->appendPixelArgument(pixel);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Pixel argument: %d,%d", pixel.x, pixel.y));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_PIXELREGION: {
            IRegion2D reg;
            m_file->read(&reg, sizeof(reg));
            msg->appendPixelRegionArgument(reg);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Pixel Region argument: %d,%d -> %d,%d", reg.lo.x, reg.lo.y, reg.hi.x, reg.hi.y));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_TIMESTAMP: {
            // Not to be confused with Terrance Stamp... Kneel before Zod!!!
            UnsignedInt stamp;
            m_file->read(&stamp, sizeof(stamp));
            msg->appendTimestampArgument(stamp);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("Timestamp argument: %d", stamp));
            }
#endif
            break;
        }
        case ARGUMENTDATATYPE_WIDECHAR: {
            WideChar theid = static_cast<WideChar>(readReplayWideChar());
            msg->appendWideCharArgument(theid);
#ifdef DEBUG_LOGGING
            if (m_doingAnalysis) {
                DEBUG_LOG(("WideChar argument: %d (%lc)", theid, theid));
            }
#endif
            break;
        }
        default:
            break;
    }
}

/**
 * This needs to be called for every frame during playback. Basically it prevents the user from inserting.
 */
RecorderClass::CullBadCommandsResult RecorderClass::cullBadCommands() {
    CullBadCommandsResult result;

    if (m_doingAnalysis) {
        return result;
    }

    GameMessage* msg = TheCommandList->getFirstMessage();
    GameMessage* next = nullptr;

    while (msg != nullptr) {
        next = msg->next();
        if (msg->getType() > GameMessage::MSG_BEGIN_NETWORK_MESSAGES &&
            msg->getType() < GameMessage::MSG_END_NETWORK_MESSAGES) {
            DEBUG_ASSERTCRASH(msg->getType() != GameMessage::MSG_LOGIC_CRC,
                              ("Use MSG_LOGIC_CRC_PLAYBACK instead of MSG_LOGIC_CRC during replay playback"));

            deleteInstance(msg);
        } else if (msg->getType() == GameMessage::MSG_CLEAR_GAME_DATA) {
            result.hasClearGameDataMessage = true;
        }
        // Track pending MSG_NEW_GAME to defer frame 0 replay commands (#315, #325)
        else if (msg->getType() == GameMessage::MSG_NEW_GAME) {
            result.hasNewGameMessage = true;
        }

        msg = next;
    }

    return result;
}

/**
 * returns the directory that holds the replay files.
 */
AsciiString RecorderClass::getReplayDir() {
    AsciiString tmp = TheGlobalData->getPath_UserData();
    // Use POSIX separator on non-Windows so replay files are stored in the actual Replays directory.
#ifdef _WIN32
    tmp.concat("Replays\\");
#else
    tmp.concat("Replays/");
#endif
    return tmp;
}

/**
 * returns the path to open for a replay filename in the replay directory or an absolute replay path.
 */
AsciiString RecorderClass::getReplayPathForRead(const AsciiString& filenameOrPath) {
    if (isAbsolutePath(filenameOrPath.str())) {
        return filenameOrPath;
    }

    // Distinguish between CWD-relative paths (with directories) and bare filenames
    if (strchr(filenameOrPath.str(), '/') != nullptr || strchr(filenameOrPath.str(), '\\') != nullptr) {
        return filenameOrPath;
    }

    AsciiString tmp = getReplayDir();
    tmp.concat(filenameOrPath);
    return tmp;
}

/**
 * returns the directory that holds the archived replay files.
 */
AsciiString RecorderClass::getReplayArchiveDir() {
    AsciiString tmp = TheGlobalData->getPath_UserData();
    // Use POSIX separator on non-Windows so archived replays are stored in the actual directory.
#ifdef _WIN32
    tmp.concat("ArchivedReplays\\");
#else
    tmp.concat("ArchivedReplays/");
#endif
    return tmp;
}

/**
 * returns the file extension for the replay files.
 */
AsciiString RecorderClass::getReplayExtention() {
    return AsciiString(replayExtention);
}

/**
 * returns the file name used for the replay file that is recorded to.
 */
AsciiString RecorderClass::getLastReplayFileName() {
#if defined(RTS_DEBUG)
    if (TheNetwork && TheGlobalData->m_saveStats) {
        GameInfo* game = nullptr;
        if (TheLAN) {
            game = TheLAN->GetMyGame();
        }
#if defined(SAGE_USE_GAMESPY)
        else if (TheGameSpyInfo) {
            game = TheGameSpyGame;
        }
#endif
        if (game) {
            AsciiString players;
            AsciiString full;
            AsciiString fullPlusNum;
            const AsciiString mapPath = game->getMap();
            const char* mapName = getFileName(mapPath.str());
            for (Int i = 0; i < MAX_SLOTS; ++i) {
                GameSlot* slot = game->getSlot(i);
                if (slot && slot->isHuman()) {
                    AsciiString player;
                    player.format("%ls_", slot->getName().str());
                    players.concat(player);
                }
            }
            full.format("%s%s_%d_%d", players.str(), mapName, game->getSeed(), game->getLocalSlotNum());
            AsciiString testString;
            testString.format("%s%s%s", getReplayDir().str(), full.str(), replayExtention);

            FILE* fp;
            fp = fopen(testString.str(), "rb");
            if (fp) {
                fclose(fp);
            } else {
                return full;
            }
            Int test = 1;
            while (test < 20) {
                fullPlusNum.format("%s_%d", full.str(), test);
                testString.format("%s%s%s", getReplayDir().str(), fullPlusNum.str(), replayExtention);
                fp = fopen(testString.str(), "rb");
                if (fp) {
                    fclose(fp);
                    ++test;
                } else {
                    return fullPlusNum;
                }
            }
            return fullPlusNum;
        }
    }
#endif

    AsciiString filename;
    if (rts::ClientInstance::getInstanceId() > 1u) {
        filename.format("%s_Instance%.2u", lastReplayFileName, rts::ClientInstance::getInstanceId());
    } else {
        filename = lastReplayFileName;
    }
    return filename;
}

/**
 * return the current operating mode of TheRecorder.
 */
RecorderModeType RecorderClass::getMode() {
    return m_mode;
}

Bool RecorderClass::isRecording() const {
    return m_mode == RECORDERMODETYPE_RECORD && m_file != nullptr;
}

///< Show or Hide the Replay controls
void RecorderClass::initControls() {
    NameKeyType parentReplayControlID = TheNameKeyGenerator->nameToKey("ReplayControl.wnd:ParentReplayControl");
    GameWindow* parentReplayControl = TheWindowManager->winGetWindowFromId(nullptr, parentReplayControlID);

    Bool show = (getMode() != RECORDERMODETYPE_PLAYBACK);
    if (parentReplayControl) {
        parentReplayControl->winHide(show);  // show the replay control window.
    }
}

///< is this a multiplayer game (record OR playback)?
Bool RecorderClass::isMultiplayer() {

    if (isPlaybackMode()) {
        GameSlot* slot;
        for (int i = 0; i < MAX_SLOTS; ++i) {
            slot = m_gameInfo.getSlot(i);
            if (slot && slot->isOccupied()) {  ///< slots default to closed for non-networked games
                return true;
            }
        }
    }
    if (TheGameLogic->getGameMode() == GAME_SINGLE_PLAYER) {
        return false;  // single player isn't multiplayer.
    }
    if (TheGameLogic->getGameMode() == GAME_SHELL) {
        return false;  // shell isn't multiplayer.
    }
    if (TheNetwork || TheSkirmishGameInfo) {
        return true;
    }

    return false;
}

/**
 * Create a new recorder object.
 */
RecorderClass* createRecorder() {
    return NEW RecorderClass;
}
