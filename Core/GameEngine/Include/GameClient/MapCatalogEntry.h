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

// GeneralsX @feature fnc12 15/12/2026 One map of a map list (GameClient/MapCatalog.h): its path as the map cache knows it
// (lower case) and what the cache read about it. The metadata belongs to the map cache and lives as long as its entry.

#pragma once

#include "Common/AsciiString.h"

class MapMetaData;

struct MapCatalogEntry {
    AsciiString fileName;
    const MapMetaData* metaData = nullptr;
};
