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

class MapFileStamps;

// The files a map's END identity is made of, stamped (MapFileStamp): the map file and the side files an EA map is
// converted with (EndMapSource::sideFilePaths). Whether the file is an END map file is in its bytes, not in its name,
// so the side files are stamped for every map; for an END map file one of them changing only computes its identity
// again. MapCache keeps the stamps with the identity and computes it again when they differ.
class MapIdentitySources {
  public:
    explicit MapIdentitySources(const MapFileStamps& mapFileStamps);

    // The stamps of the map file at mapPath and of its side files, in the order of EaMapSideFilePaths::all.
    std::vector<MapFileStamp> stamps(std::string_view mapPath) const;

  private:
    const MapFileStamps& mapFileStamps;
};
