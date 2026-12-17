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

// GeneralsX @bugfix fnc12 10/12/2026 A window's push buttons, and pressing one (GameClient/WindowButtons.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/WindowButtons.h"

#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Gadget.h"

void WindowButtons::collect(GameWindow* window,
                            std::vector<GameWindow*>& buttons,
                            std::vector<ShellButton>& shellButtons) const {
    if (BitIsSet(window->winGetStyle(), GWS_PUSH_BUTTON)) {
        ShellButton shellButton;
        shellButton.name = window->winGetInstanceData()->m_decoratedNameString.str();
        shellButton.visible = this->isShown(window);
        shellButton.enabled = window->winGetEnabled();
        buttons.push_back(window);
        shellButtons.push_back(shellButton);
    }
    for (GameWindow* child = window->winGetChild(); child != nullptr; child = child->winGetNext()) {
        this->collect(child, buttons, shellButtons);
    }
}

void WindowButtons::press(GameWindow* button) const {
    TheWindowManager->winSendSystemMsg(button->winGetInstanceData()->getOwner(),
                                       GBM_SELECTED,
                                       (WindowMsgData)button,
                                       button->winGetWindowId());
}

Bool WindowButtons::isShown(GameWindow* window) const {
    for (; window != nullptr; window = window->winGetParent()) {
        if (window->winIsHidden()) {
            return FALSE;
        }
    }
    return TRUE;
}
