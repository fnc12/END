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

#include "PreRTS.h"
#include "Common/SaveLoadFailureReason.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "GameClient/MessageBox.h"
#include "GameClient/SaveLoadFeedback.h"

static UnicodeString getUnicodeSavePath(const AsciiString& filename) {
    UnicodeString unicodePath;
    unicodePath.translate(TheGameState->getFilePathInSaveDirectory(filename));
    return unicodePath;
}

void presentSaveResult(const SaveResult& result) {
    switch (result.saveCode) {
        case SC_OK: {
            TheInGameUI->message(TheGameText->fetch("GUI:GameSaveComplete"));
            break;
        }
        case SC_UNABLE_TO_OPEN_FILE: {
            TheInGameUI->message("GUI:Error");
            break;
        }
        case SC_ERROR: {
            UnicodeString msg;
            msg.format(TheGameText->fetch("GUI:ErrorSavingGame"), getUnicodeSavePath(result.filename).str());
            MessageBoxOk(TheGameText->fetch("GUI:Error"), msg, nullptr);
            break;
        }
        default: {
            break;
        }
    }
}

void presentLoadResult(SaveCode result, const AsciiString& filename) {
    if (result == SC_INVALID_DATA) {
        UnicodeString msg;
        // GeneralsX @feature fnc12 08/12/2026 The reason a part of the game gave (an END trigger state that does
        // not map), else the generic line.
        const std::string& reason = SaveLoadFailureReason::get();
        if (reason.empty()) {
            msg.format(TheGameText->fetch("GUI:ErrorLoadingGame"), getUnicodeSavePath(filename).str());
        } else {
            msg.translate(AsciiString(reason.c_str()));
        }
        MessageBoxOk(TheGameText->fetch("GUI:Error"), msg, nullptr);
    }
    SaveLoadFailureReason::clear();
}
