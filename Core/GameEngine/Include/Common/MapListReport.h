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

// END @feature fnc12 15/12/2026 -listMaps: what the Skirmish map dialog lists, printed without starting the game
// (docs/HOWTO/LIST_MAPS.md). The engine makes only the file systems (the game's archives hold the official and END
// maps and their MapCache.ini), the name keys (the map reader's waypoint keys) and the game's strings (the official maps'
// names); no window, graphics, audio, INI data, logic or client (GameEngine::initForMapLists). A map cache of its own
// reads the folders as the game does, writing nothing (MapCache::setWritesCacheFiles), and a MapCatalog builds each
// tab's list as the dialog does. Output on stdout, lines starting "LIST_MAPS ": the user data folder and where its path
// came from, the map folders, each tab's maps (players, name, file), the maps found but left out and why, and a last
// line "LIST_MAPS ok ...". Exit code 0.
//
// -listMapsIdentitySearch also searches the maps twice for an identity no map has, as the replay list does for a replay
// whose map is not found by its name (MapCache::findMapByIdentity), an update of the cache before each search. A line
// per search: "LIST_MAPS identity_search pass=<1|2> computed=<N> stored=<N> ms=<N>", the END identities computed and
// taken from the ones kept between runs. The second search computes none while no map file changed: each opening of
// the replay list computed them all again, 2.3 s on the Mac (card 1195).

#pragma once

#include "Lib/BaseType.h"

class MapCache;

class MapListReport {
  public:
    static Bool isRequested();
    static void request();

    Int run() const;

  private:
    // The searches of -listMapsIdentitySearch.
    void searchIdentity(MapCache& mapCache) const;

    static Bool requested;
};
