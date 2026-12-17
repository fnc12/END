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

// GeneralsX @bugfix fnc12 09/12/2026 -headless -lanNamesCheck (Common/LanNamesCheck.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/LanNamesCheck.h"

#include "GameClient/MapUtil.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/LANGameInfo.h"

#include <cstdio>

LanNamesCheck TheLanNamesCheck;

namespace {
    // "Aleksandr Kolesnikov" in Russian, 20 letters; each player's name ends in a letter of its own.
    UnicodeString playerName(Int slot) {
        UnicodeString name(L"\x0410\x043B\x0435\x043A\x0441\x0430\x043D\x0434\x0440 "
                           L"\x041A\x043E\x043B\x0435\x0441\x043D\x0438\x043A\x043E\x0432");
        name.truncateTo(g_lanPlayerNameLength - 1);
        name.concat(static_cast<WideChar>(0x0430 + slot));
        return name;
    }

    Bool fail(const char* what) {
        fprintf(stderr, "LAN_NAMES_CHECK error: %s\n", what);
        fflush(stderr);
        return FALSE;
    }
}

Int LanNamesCheck::run() const {
    // GameInfoToAsciiString holds the options to the lobby's limit only with TheLAN.
    if (TheLAN == nullptr) {
        TheLAN = NEW LANAPI();
    }
    LANGameInfo game;
    game.setMap(getDefaultMap(TRUE));
    game.setSeed(7);
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        LANGameSlot slot;
        slot.setState(SLOT_PLAYER, playerName(slotIndex), 0x0A000001u + slotIndex);
        slot.setPort(8088);
        slot.setColor(slotIndex);
        slot.setStartPos(slotIndex);
        slot.setTeamNumber(slotIndex % 2);
        game.setSlot(slotIndex, slot);
    }
    const AsciiString options = GameInfoToAsciiString(&game);
    fprintf(stderr,
            "LAN_NAMES_CHECK options length=%d limit=%d name_length=%d map=%s\n",
            options.getLength(),
            m_lanMaxOptionsLength,
            g_lanPlayerNameLength,
            game.getMap().str());
    fprintf(stderr, "LAN_NAMES_CHECK options %s\n", options.str());
    Bool passed = TRUE;
    if (options.isEmpty() || options.getLength() > m_lanMaxOptionsLength) {
        passed = fail("the options do not fit the lobby's message");
    }

    LANMessage message;
    memset(&message, 0, sizeof(message));
    strlcpy(message.GameInfo.options, options.str(), ARRAY_SIZE(message.GameInfo.options));
    LANGameInfo received;
    if (!ParseAsciiStringToGameInfo(&received, AsciiString(message.GameInfo.options))) {
        passed = fail("the options sent in a lobby message do not parse back");
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const UnicodeString sent = playerName(slotIndex);
        const GameSlot* slot = received.getConstSlot(slotIndex);
        const UnicodeString back = slot != nullptr ? slot->getName() : UnicodeString::TheEmptyString;
        // A lobby message's sender name (LANMessage::name), written and read as LANAPI does.
        CopyWcharToWindowsWideChar(message.name, sent.str(), ARRAY_SIZE(message.name) - 1);
        const UnicodeString inMessage(GetWindowsWideCharAsWchar(message.name));
        AsciiString backText;
        backText.translate(back);
        fprintf(stderr,
                "LAN_NAMES_CHECK slot=%d sent_letters=%d back_letters=%d same=%s in_message=%s\n",
                slotIndex,
                sent.getLength(),
                back.getLength(),
                back.compare(sent) == 0 ? "yes" : "no",
                inMessage.compare(sent) == 0 ? "whole" : "cut");
        if (sent.getLength() != g_lanPlayerNameLength) {
            passed = fail("a test name is not of the lobby's name length");
        }
        if (back.compare(sent) != 0) {
            passed = fail("a name did not come back whole from the options");
        }
        if (inMessage.compare(sent) != 0) {
            passed = fail("a name does not fit a lobby message");
        }
    }
    fprintf(stderr,
            "LAN_NAMES_CHECK %s players=%d name_length=%d options=%d/%d\n",
            passed ? "ok" : "error",
            MAX_SLOTS,
            g_lanPlayerNameLength,
            options.getLength(),
            m_lanMaxOptionsLength);
    fflush(stderr);
    return passed ? 0 : 1;
}
