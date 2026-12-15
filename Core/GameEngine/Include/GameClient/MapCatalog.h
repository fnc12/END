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

// GeneralsX @feature fnc12 15/12/2026 The map lists of the map dialogs, built from the maps a map cache found: the one
// place that decides which map a list shows, in which order, and which found maps it leaves out. The dialogs fill their
// list boxes from it (populateMapListbox, populateSkirmishMapListbox) and -listMaps prints it (Common/MapListReport.h),
// so the two cannot disagree. A list: the maps of one folder (the game's Maps, from its archives, or the user data
// folder's Maps) and one tab (GameClient/MapListTabs.h), multiplayer or solo, by start position count (1 to MAX_SLOTS)
// and then by display name. Two maps of a list with the same display name show once (the later path in the cache);
// the other is a rejection. Holds a reference to the cache: the cache outlives the catalog.

#pragma once

#include "GameClient/MapCatalogEntry.h"
#include "GameClient/MapCatalogRejection.h"
#include "GameClient/MapListTab.h"

#include <optional>
#include <vector>

class MapCache;

class MapCatalog {
  public:
    explicit MapCatalog(const MapCache& mapCache);

    // The folder whose maps a list shows, in lower case: the game's "maps" or the user data folder's.
    AsciiString directory(Bool useSystemMaps) const;

    // One list: the maps of the folder, of the tab when one is given, multiplayer or solo.
    std::vector<MapCatalogEntry> list(std::optional<MapListTab> tab, Bool useSystemMaps, Bool isMultiplayer) const;
    // The maps of the folder and tab a list leaves out, with the reason; the user folder's also the files the map
    // cache left out when it read the folder.
    std::vector<MapCatalogRejection>
    rejections(std::optional<MapListTab> tab, Bool useSystemMaps, Bool isMultiplayer) const;

    // The Skirmish map dialog's list of a tab: the multiplayer maps; Unofficial Maps the solo maps first, as EA's User
    // Maps did.
    std::vector<MapCatalogEntry> skirmishList(MapListTab tab) const;
    std::vector<MapCatalogRejection> skirmishRejections(MapListTab tab) const;

  private:
    void collect(std::optional<MapListTab> tab,
                 Bool useSystemMaps,
                 Bool isMultiplayer,
                 std::vector<MapCatalogEntry>* entries,
                 std::vector<MapCatalogRejection>* rejections) const;

    const MapCache& mapCache;
};
