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

// GeneralsX @feature fnc12 14/12/2026 A tab of the map dialogs (skirmish, LAN and online game setup): END's own maps
// (the END map files of the archives END brings, EndMaps.big), EA's official maps, and the player's own maps (the user
// data folder's Maps). Each map is in one tab only (GameClient/MapListTabs.h).

#pragma once

enum class MapListTab {
    EndMaps,
    OfficialMaps,
    UnofficialMaps,
};
