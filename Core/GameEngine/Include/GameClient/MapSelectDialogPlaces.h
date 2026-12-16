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

// GeneralsX @feature fnc12 14/12/2026 Where the map dialog (GameClient/MapSelectDialog.h) puts its parts, in pixels on
// the screen (the dialog covers the whole screen at 0, 0, so its parts' places in it are their places on the screen).

#pragma once

#include <array>

#include "GameClient/WindowRectangle.h"

struct MapSelectDialogPlaces {
    // The dialog's panel; around it the screen is dimmed.
    WindowRectangle panel;
    // EA's "Select a map".
    WindowRectangle title;
    // The tabs, left to right in MapListTabs::order(); the rest of their row is free (for a search field later).
    std::array<WindowRectangle, 3> tabs;
    WindowRectangle mapList;
    // Square, right of the list.
    WindowRectangle preview;
    // GeneralsX @feature fnc12 16/12/2026 Under the preview, as wide as its column: the map's name, players, author
    // and description (GameClient/MapInfoText.h).
    WindowRectangle mapInfo;
    WindowRectangle acceptButton;
    WindowRectangle cancelButton;
};
