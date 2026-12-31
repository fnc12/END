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

#pragma once

#include "Common/MapFileStamp.h"

#include <string_view>
#include <vector>

class MapIdentitySources;
struct MapIdentityRecord;

// What MapCache does with a map's END identity when it is asked for (computeEndIdentity): keep the one it has, take
// the one kept from an earlier run (MapIdentityStore) or compute it (read, convert, digest). Computing the identity of
// every map each time the replay list opened was 2.3 s on the Mac (card 1195); it is computed again only when the
// stamps of the map's files (MapIdentitySources) differ from the ones it was computed from.
class MapIdentityCheck {
  public:
    enum class Action {
        // The identity the map has is the one of its files.
        keep,
        // The stored record is the identity of its files.
        takeStored,
        // The files changed or the identity was never computed: read, convert and digest them.
        compute,
    };

    // What a map knows of its identity (MapMetaData).
    struct State {
        // Since the last MapCache::updateCache: the files are stamped again by the first check after an update only.
        bool checked = false;
        // The stamps of the files the identity was computed from or taken for; empty while it never was.
        std::vector<MapFileStamp> sources;
    };

    explicit MapIdentityCheck(const MapIdentitySources& mapIdentitySources);

    // What to do with the identity of the map at mapPath, stored: the record kept for it, nullptr when none is.
    // Marks the state checked and, when it stamps the files, keeps their stamps in it.
    Action check(std::string_view mapPath, State& state, const MapIdentityRecord* stored) const;

  private:
    const MapIdentitySources& mapIdentitySources;
};
