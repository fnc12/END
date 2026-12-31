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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/MapIdentitySources.h"

#include "Common/EaMapSideFilePaths.h"
#include "Common/EndMapSource.h"
#include "Common/MapFileStamps.h"

#include <optional>

MapIdentitySources::MapIdentitySources(const MapFileStamps& mapFileStamps) : mapFileStamps(mapFileStamps) {}

std::vector<MapFileStamp> MapIdentitySources::stamps(std::string_view mapPath) const {
    std::vector<MapFileStamp> mapFileStampList;
    mapFileStampList.push_back(this->mapFileStamps.stamp(mapPath));
    const EndMapSource endMapSource;
    if (const std::optional<EaMapSideFilePaths> eaMapSideFilePaths = endMapSource.sideFilePaths(mapPath)) {
        for (const std::string_view sideFilePath: eaMapSideFilePaths->all()) {
            mapFileStampList.push_back(this->mapFileStamps.stamp(sideFilePath));
        }
    }
    return mapFileStampList;
}
