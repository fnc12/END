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

// The side mouse buttons in the shell and in a match (GameClient/MouseSideButtons.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/MouseSideButtons.h"

#include <optional>

#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "GameClient/EscapeRouting.h"
#include "GameClient/InGameOverlays.h"
#include "GameClient/InGameUI.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Shell.h"
#include "GameLogic/GameLogic.h"

bool MouseSideButtons::press(MouseSideButton mouseSideButton) const {
    if (mouseSideButton != MouseSideButton::Back) {
        return false;
    }
    if (TheShell == nullptr) {
        return false;
    }
    const bool inMatch = TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame();
    if (TheShell->isShellActive()) {
        // A shell screen over a match (the in-game Options) is left to the match's own keys.
        return !inMatch && this->pressShellEscape();
    }
    return inMatch && this->closeInGameOverlay();
}

bool MouseSideButtons::pressShellEscape() const {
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

bool MouseSideButtons::closeInGameOverlay() const {
    const InGameOverlays inGameOverlays;
    const EscapeRouting escapeRouting;
    const std::optional<EscapeTarget> escapeTarget =
        escapeRouting.routeBack(TheInGameUI != nullptr && TheInGameUI->isQuitMenuVisible(), inGameOverlays.list());
    if (!escapeTarget) {
        return false;
    }
    inGameOverlays.close(*escapeTarget);
    return true;
}
