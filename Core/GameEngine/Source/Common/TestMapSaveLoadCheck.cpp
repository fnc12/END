/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include "Common/TestMapSaveLoadCheck.h"

#include "Common/GameState.h"
#include "Common/SaveLoadFailureReason.h"
#include "GameLogic/GameLogic.h"

#include <format>
#include <iostream>

TestMapSaveLoadCheck::TestMapSaveLoadCheck(const AsciiString& loadFile) : loadFile(loadFile) {}

Bool TestMapSaveLoadCheck::saveAndLoad() const {
    const UnsignedInt frame = TheGameLogic->getFrame();
    const UnsignedInt crcBefore = TheGameLogic->getCRC(CRC_RECALC);
    AsciiString fileName = this->loadFile;
    if (fileName.isEmpty()) {
        const SaveResult saveResult =
            TheGameState->saveGame("TestMapSaveLoad.sav", UnicodeString(L"TestMap"), SaveFileType::normal);
        if (saveResult.saveCode != SC_OK) {
            std::cerr << std::format("TEST_MAP error: the save at frame {:d} failed (code {:d})\n",
                                     frame,
                                     static_cast<int>(saveResult.saveCode));
            return FALSE;
        }
        fileName = saveResult.filename;
    }
    // The END version the save names, read back from the file as the load menu
    // reads it (GameState::getSaveGameInfoFromFile throws on a file it cannot read).
    SaveGameInfo savedGameInfo;
    try {
        TheGameState->getSaveGameInfoFromFile(fileName, &savedGameInfo);
    } catch (...) {
        std::cerr << std::format("TEST_MAP error: the save '{}' cannot be read\n", fileName.str());
        return FALSE;
    }
    AvailableGameInfo availableGameInfo;
    availableGameInfo.filename = fileName;
    availableGameInfo.saveGameInfo.saveFileType = savedGameInfo.saveFileType;
    availableGameInfo.next = nullptr;
    availableGameInfo.prev = nullptr;
    const SaveCode loadCode = TheGameState->loadGame(availableGameInfo);
    if (loadCode != SC_OK) {
        // With the player's reason, when the load gave one.
        std::cerr << std::format("TEST_MAP error: loading the save of frame {:d} failed (code {:d}) reason='{}'\n",
                                 frame,
                                 static_cast<int>(loadCode),
                                 SaveLoadFailureReason::get().c_str());
        return FALSE;
    }
    const UnsignedInt crcAfter = TheGameLogic->getCRC(CRC_RECALC);
#if RTS_ZEROHOUR
    const AsciiString& endVersion = savedGameInfo.endVersion;
#else
    // The base game's saves keep no END version (GameState is Zero Hour's).
    const AsciiString endVersion;
#endif
    std::cerr << std::format("TEST_MAP save_load frame={:d} loaded_frame={:d} crc_before={:08X} crc_after={:08X} "
                             "file='{}' end_version='{}'\n",
                             frame,
                             TheGameLogic->getFrame(),
                             crcBefore,
                             crcAfter,
                             fileName.str(),
                             endVersion.str());
    return TRUE;
}
