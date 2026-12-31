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

#include <cstdint>
#include <string>

// A file as the file system sees it now (FileInfo): whether it is there, its size and its time. The stamps of a file
// are equal while it did not change, so the END identity of a map (MapIdentitySources) is computed again only when a
// stamp of its files changed, not each time the map cache is updated.
struct MapFileStamp {
    std::string path;
    bool exists = false;
    std::int64_t size = 0;
    std::int64_t timestamp = 0;

    bool operator==(const MapFileStamp&) const = default;
};
