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

// GeneralsX @feature fnc12 14/12/2026 The map dialog's tabs (GameClient/MapListTabs.h).

#include "GameClient/MapListTabs.h"

std::array<MapListTab, 3> MapListTabs::order() const
{
	return { MapListTab::EndMaps, MapListTab::OfficialMaps, MapListTab::UnofficialMaps };
}

MapListTab MapListTabs::tabOf(bool isOfficial, bool isEndMapFile) const
{
	if (!isOfficial)
		return MapListTab::UnofficialMaps;
	return isEndMapFile ? MapListTab::EndMaps : MapListTab::OfficialMaps;
}

MapListTab MapListTabs::openingTab(std::optional<MapListTab> currentMapTab) const
{
	return currentMapTab.value_or(MapListTab::EndMaps);
}
