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

// GeneralsX @feature fnc12 11/12/2026 A combo box entry -shellClicks selects (GameClient/ShellClicks.h), written
// "<window>=<entry text>": OPTIONS' resolution is "OptionsMenu.wnd:ComboBoxResolution=2560 x 1440".
// GeneralsX @feature fnc12 14/12/2026 Also a list box's entry, the row with that text in any column, selected as a click
// selects it (the list box's owner gets GLM_SELECTED): "SkirmishMapSelectMenu.wnd:ListboxMap=Straight to Hormuz (4)".

#pragma once

#include <string>

struct ShellComboBoxSelection {
    std::string windowName;

    std::string entryText;
};
