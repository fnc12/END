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

#include "Common/MapIdentityText.h"

#include <filesystem>
#include <optional>
#include <string>

// The END identities of the maps between runs of the game (MapIdentityRecord, MapIdentityText): a file of the user's
// cache directory (Platform::GetUserCacheDirectory, <cache>/endmap/identities.txt), written by the build it names.
// Without it the first replay list of every run computed the identity of every map (about 150: read, convert,
// digest), 2.3 s on the Mac (card 1195). Never shipped or transferred; deleting it only costs that time once.
class MapIdentityStore {
  public:
    // filePath: where the file is, none without a cache directory. build: the build that computed the identities;
    // empty for a build with changes not committed, whose identities are not kept.
    MapIdentityStore(std::optional<std::filesystem::path> filePath, std::string build);

    // The records of the file when this build wrote it; none else.
    MapIdentityText::Records load() const;

    // Writes the records over the file (next to it, then renamed, so a reader never sees half a file); false when it
    // cannot.
    bool save(const MapIdentityText::Records& records) const;

  private:
    std::optional<std::filesystem::path> filePath;
    std::string build;
};
