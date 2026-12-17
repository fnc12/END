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

// GeneralsX @feature fnc12 14/12/2026 Which tab of the map dialog lists a map, and which tab the dialog opens on (the
// owner's design of 14/12/2026): END's maps get their own tab, END MAPS, first and the default, and are not in OFFICIAL
// MAPS again; EA's official maps stay in OFFICIAL MAPS; the player's maps (also the END maps they made or downloaded)
// are UNOFFICIAL MAPS. Standalone (no engine types): Tests/Catch2/map_list_tabs_tests.cpp.

#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "GameClient/MapListTab.h"

class MapListTabs {
  public:
    // The tabs in the order the dialog shows them, from the left.
    std::array<MapListTab, 3> order() const;

    // The tab of a map of the map cache: an official map (from the game's own archives) that is an END map file is one
    // of END's maps, any other official map is EA's, every map of the user data folder is unofficial.
    MapListTab tabOf(bool isOfficial, bool isEndMapFile) const;

    // The tab the dialog opens on: the one the player chose last (Options.ini's MapDialogTab), also when the game's map
    // is in another tab (it is then just not shown selected); with no choice yet, the tab of the game's map, so it is
    // shown selected; END Maps when the cache does not know that map either.
    MapListTab openingTab(std::optional<MapListTab> lastChosenTab, std::optional<MapListTab> currentMapTab) const;
    // A tab's name in the user's settings file ("END", "Official", "Unofficial").
    std::string_view nameOf(MapListTab tab) const;
    // The tab of a name nameOf gives (in any case); nothing for any other text.
    std::optional<MapListTab> tabNamed(std::string_view name) const;
};
