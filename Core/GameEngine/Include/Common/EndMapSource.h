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

#include "Common/EaMapSideFilePaths.h"
#include "end_map/map_content.h"

#include <optional>
#include <string>
#include <string_view>
#include <variant>

// A map as END map content (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md
// 7.4, 7.6), read through TheFileSystem so loose files and .big archives work alike:
// - a file that starts with the SQLite header is an END map file: EndMapReader reads it (read-only,
//   from memory, hardened), whatever its extension;
// - any other file is an EA .map: end_map::EaMapConverter makes the content from it and the side
//   files of its folder, found exactly where GameLogic::loadMapINI and the map transfer looked for
//   them (map.ini, solo.ini, map.str, AssetUsage.txt, readme.txt, the <name>.tga preview);
//   through the converter cache (EndMapCache, 7.14).
// Every file is read as bytes (binary), so the content and its identity are the same on every
// platform.
class EndMapSource {
  public:
    // The bytes of a file through TheFileSystem; nothing when it cannot be opened.
    std::optional<std::string> readFile(std::string_view path) const;

    // True when the bytes are an SQLite database, so an END map file (or a damaged one).
    bool isEndMapFile(std::string_view bytes) const;

    // The content of the map at mapPath. sourceMapPath says where an EA map's side files are: the
    // map's own path, or for a map extracted from a save game the path of the map it was saved from
    // (the pristine map). Returns the reason when the map cannot be read.
    std::variant<end_map::MapContent, std::string> read(std::string_view mapPath, std::string_view sourceMapPath) const;

    // The same for a map whose bytes are already read.
    std::variant<end_map::MapContent, std::string> readBytes(std::string bytes, std::string_view sourceMapPath) const;

    // The folder of an EA map's side files, as GameLogic::loadMapINI has always cut it from the map
    // path: everything before the last path separator ("" when there is none); nothing for a path
    // shorter than four characters (loadMapINI loaded no side files then).
    std::optional<std::string> sideFileFolder(std::string_view sourceMapPath) const;

    // The paths of an EA map's side files in that folder (EaMapSideFilePaths); nothing when there is no folder.
    std::optional<EaMapSideFilePaths> sideFilePaths(std::string_view sourceMapPath) const;
};
