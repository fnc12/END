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

#pragma once

#include "end_map/map_file_row.h"

#include <map>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

// END @feature fnc12 17/12/2026 The files of the loaded map that the game opens like its own: the map's animation
// clips (end_map::MapAssetFileName, "art/w3d/<clip>.w3d"). FileSystem holds one and asks it first in openFile and
// doesFileExist; GameLogic mounts the map's files when it opens the map and unmounts them when the map is done with
// (GameLogic::reset), so another map never sees them. A map file only adds: a clip whose path the game's own files
// already have is not mounted (FileSystem::mountMapFiles), so a map cannot change what a retail name means.
class MountedMapFiles {
  public:
    // path: as the game asks for it ("Art/W3D/EndProne.w3d"); the key is FileSystem::makePathKey's.
    void add(std::string_view path, const std::vector<char>& bytes);

    void clear();

    bool isEmpty() const;

    // The bytes of the file at that path (case and separators aside), or null.
    const std::vector<char>* find(std::string_view path) const;

    using FilesByKey = std::map<std::string, std::vector<char>>;

    // END @refactor fnc12 18/12/2026 The mounted paths as keys, in order: a view over the files, nothing copied.
    std::ranges::keys_view<std::ranges::ref_view<const FilesByKey>> keys() const;

  private:
    // The key of a path, "" when it does not fit FileSystem::makePathKey's buffer.
    std::string keyOf(std::string_view path) const;

    FilesByKey filesByKey;
};
