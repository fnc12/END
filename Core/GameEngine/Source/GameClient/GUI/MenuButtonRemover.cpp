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

// GeneralsX @feature fnc12 15/12/2026 Takes a button out of a menu column (GameClient/MenuButtonRemover.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/MenuButtonRemover.h"

#include "Common/NameKeyGenerator.h"
#include "GameClient/GameWindowManager.h"

#include <cstdio>
#include <string>

Bool MenuButtonRemover::remove(GameWindow& root, std::string_view buttonName) const {
    const std::string name(buttonName);
    const NameKeyType buttonId = TheNameKeyGenerator->nameToKey(name.c_str());
    GameWindow* button = TheWindowManager->winGetWindowFromId(&root, buttonId);
    if (button == nullptr) {
        return FALSE;
    }
    GameWindow* column = button->winGetParent();
    if (column == nullptr) {
        return FALSE;
    }
    ICoord2D buttonPosition;
    ICoord2D buttonSize;
    button->winGetPosition(&buttonPosition.x, &buttonPosition.y);
    button->winGetSize(&buttonSize.x, &buttonSize.y);

    // The step: from this button to the next one below it in the column; its own height when it is the last.
    Int step = buttonSize.y;
    Int nearestBelow = -1;
    for (GameWindow* sibling = column->winGetChild(); sibling != nullptr; sibling = sibling->winGetNext()) {
        ICoord2D siblingPosition;
        sibling->winGetPosition(&siblingPosition.x, &siblingPosition.y);
        if (sibling != button && siblingPosition.y > buttonPosition.y &&
            (nearestBelow < 0 || siblingPosition.y < nearestBelow)) {
            nearestBelow = siblingPosition.y;
        }
    }
    if (nearestBelow >= 0) {
        step = nearestBelow - buttonPosition.y;
    }

    for (GameWindow* sibling = column->winGetChild(); sibling != nullptr; sibling = sibling->winGetNext()) {
        ICoord2D siblingPosition;
        sibling->winGetPosition(&siblingPosition.x, &siblingPosition.y);
        if (sibling != button && siblingPosition.y > buttonPosition.y) {
            sibling->winSetPosition(siblingPosition.x, siblingPosition.y - step);
        }
    }

    ICoord2D buttonScreenPosition;
    button->winGetScreenPosition(&buttonScreenPosition.x, &buttonScreenPosition.y);
    for (GameWindow* frame = column; frame != nullptr && frame != &root; frame = frame->winGetParent()) {
        ICoord2D framePosition;
        ICoord2D frameSize;
        frame->winGetScreenPosition(&framePosition.x, &framePosition.y);
        frame->winGetSize(&frameSize.x, &frameSize.y);
        if (framePosition.y + frameSize.y > buttonScreenPosition.y + buttonSize.y) {
            frame->winSetSize(frameSize.x, frameSize.y - step);
        }
    }

    TheWindowManager->winDestroy(button);
    std::fprintf(stderr, "MENU_BUTTON removed=%s step=%d\n", name.c_str(), step);
    return TRUE;
}
