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

// GeneralsX @feature fnc12 15/12/2026 The side mouse buttons in the shell (GameClient/ShellMouseSideButtons.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/ShellMouseSideButtons.h"

#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Shell.h"
#include "GameLogic/GameLogic.h"

bool ShellMouseSideButtons::press(MouseSideButton mouseSideButton) const {
    if (mouseSideButton != MouseSideButton::Back) {
        return false;
    }
    if (TheShell == nullptr || !TheShell->isShellActive()) {
        return false;
    }
    if (TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame()) {
        return false;
    }
    // Headless the keyboard has no key table: the hot key translator would read past it.
    if (TheMessageStream == nullptr || TheGlobalData == nullptr || TheGlobalData->m_headless) {
        return false;
    }
    GameMessage* down = TheMessageStream->appendMessage(GameMessage::MSG_RAW_KEY_DOWN);
    down->appendIntegerArgument(KEY_ESC);
    down->appendIntegerArgument(KEY_STATE_DOWN);
    GameMessage* up = TheMessageStream->appendMessage(GameMessage::MSG_RAW_KEY_UP);
    up->appendIntegerArgument(KEY_ESC);
    up->appendIntegerArgument(KEY_STATE_UP);
    return true;
}
