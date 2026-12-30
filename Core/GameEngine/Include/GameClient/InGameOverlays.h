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

// The windows shown over a game that Esc, and the Back side button of the mouse, close before anything else
// (GameClient/EscapeRouting.h): the player list Tab opens (Diplomacy.wnd) and the General's Powers window
// (GeneralsExpPoints.wnd, opened by the control bar's general's star). Shared by CommandTranslator (Esc) and
// GameClient/MouseSideButtons.h (Back), so both see and close the same windows. Client only: hiding a window is
// no game logic, nothing reaches the network or the recorder.

#pragma once

#include <vector>

#include "GameClient/EscapeTarget.h"
#include "GameClient/InGameOverlay.h"

class InGameOverlays {
  public:
    // The windows with whether each is open, topmost first, as EscapeRouting expects.
    std::vector<InGameOverlay> list() const;

    // Closes that window as its own close button does (the General's Powers window's ButtonExit). The pause menu and
    // the online sign-in's windows are not windows over a game: nothing.
    void close(EscapeTarget escapeTarget) const;
};
