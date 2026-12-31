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

#include <cstdint>
#include <string>
#include <vector>

// A map's END identity as MapCache computed it, with the stamps of the files it was made of (MapIdentitySources):
// what MapIdentityStore keeps between runs of the game, so the identity is not computed again while the files stay.
struct MapIdentityRecord {
    // The map's lower case path, as MapMetaData::m_fileName.
    std::string mapPath;
    std::vector<MapFileStamp> sources;
    std::uint32_t crc = 0;
    std::uint32_t size = 0;

    bool operator==(const MapIdentityRecord&) const = default;
};
