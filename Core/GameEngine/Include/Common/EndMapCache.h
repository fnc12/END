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

#include "end_map/content_digest.h"
#include "end_map/ea_map_sources.h"
#include "end_map/map_content.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// GeneralsX @feature fnc12 01/12/2026 The converter cache (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md
// 7.6, 7.14): EA maps converted to END map content are kept as files in the user's cache directory
// (Platform::GetUserCacheDirectory, <cache>/endmap/), so a converted map exists as an .endmap file the
// game can hand on. An entry is <key>.endmap, the converted map written canonically, and <key>.digest,
// its content digest; the key (end_map::EaMapCacheKey) covers the bytes of every source file, which
// side files exist, the game and the converter version. An entry is used only when the file reads
// (EndMapReader, the same hardened read as any map), is the current converter's output for that game
// and its content has the stored digest; anything else is converted again and the entry written anew.
// Never shipped, never transferred as a cache; the content is the same with or without it.
class EndMapCache {
  public:
    // The content of an EA map: from its entry when that is sound, else converted (and stored).
    end_map::MapContent convert(const end_map::EaMapSources& eaMapSources) const;

    // Where the entry of these sources is (whether it exists or not); nothing without a cache directory.
    std::optional<std::filesystem::path> entryPath(const end_map::EaMapSources& eaMapSources) const;

  private:
    std::optional<std::filesystem::path> directory() const;

    std::optional<std::string> readFile(const std::filesystem::path& path) const;

    bool writeFile(const std::filesystem::path& path, std::string_view bytes) const;

    std::string digestText(const end_map::ContentDigest& contentDigest) const;

    std::optional<end_map::MapContent> readEntry(const std::filesystem::path& mapPath,
                                                 const std::filesystem::path& digestPath,
                                                 const end_map::EaMapSources& eaMapSources) const;

    void writeEntry(const std::filesystem::path& mapPath,
                    const std::filesystem::path& digestPath,
                    const end_map::MapContent& mapContent) const;
};
