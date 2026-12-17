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

// GeneralsX @bugfix fnc12 10/12/2026 A message box answers Esc and Enter (GameClient/MessageBoxKeys.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/MessageBoxKeys.h"

#include <optional>
#include <vector>

#include "GameClient/EscapeRouting.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/WindowButtons.h"

Bool MessageBoxKeys::handleKey(MessageBoxKey key, Bool released) const {
    if (TheWindowManager == nullptr) {
        return FALSE;
    }
    GameWindow* modal = TheWindowManager->winGetModalTop();
    if (modal == nullptr || modal->winIsHidden()) {
        return FALSE;
    }
    const WindowButtons windowButtons;
    std::vector<GameWindow*> buttons;
    std::vector<ShellButton> shellButtons;
    windowButtons.collect(modal, buttons, shellButtons);
    const EscapeRouting escapeRouting;
    const std::optional<std::size_t> buttonIndex = escapeRouting.messageBoxButton(key, shellButtons);
    if (!buttonIndex) {
        return FALSE;
    }
    if (released) {
        windowButtons.press(buttons.at(*buttonIndex));
    }
    return TRUE;
}
