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

#include <array>
#include <string>
#include <string_view>

// The side files of an EA map, by the names and separators the engine has always used for them
// (GameLogic::loadMapINI: "/map.ini", "/solo.ini", "\\map.str", "\\AssetUsage.txt"; the map transfer: "\\readme.txt"
// and "<folder>\\<name>.tga"): EndMapSource::sideFilePaths makes them from the map's path. The converter reads them
// (EndMapSource::readBytes), and the map's END identity is made of them (MapIdentitySources).
struct EaMapSideFilePaths {
    std::string mapIni;
    std::string soloIni;
    std::string mapStringFile;
    std::string assetUsage;
    std::string readme;
    std::string preview;

    // All of them, in the order of the fields.
    std::array<std::string_view, 6> all() const;

    bool operator==(const EaMapSideFilePaths&) const = default;
};
