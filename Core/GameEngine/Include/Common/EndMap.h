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

#include "end_map/map_content.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// GeneralsX @feature fnc12 01/12/2026 TheEndMap: the map of the game being played, as END map
// content (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.4). GameLogic opens it at the top of
// the map load, before the INI layer: an END map file as it is, an EA map converted with its side
// files (EndMapSource). Everything of the map is then taken from it: the INI layer and the strings
// (GameLogic::loadMapINI), the chunks (CachedFileInputStream serves them for the map's path, so the
// DataChunk readers do not change) and the file a save game embeds. It stays open until the next
// map is opened or the game is reset.
class EndMap {
  public:
    // Opens the map the game loads (TheGlobalData->m_mapName). A map extracted from a save game into
    // the save directory takes an EA map's side files from the map it was saved from, as the engine
    // always did. Returns false (and logs why) when the map cannot be read; nothing is open then,
    // and the map load fails as it does for a missing map.
    bool open(std::string_view mapPath);

    void close();

    bool isOpen() const;

    // The open map's path, as given to open().
    const std::string& mapPath() const;

    const end_map::MapContent& content() const;

    // True when the map was read from an END map file, false for an EA map converted at the open.
    bool isFromEndMapFile() const;

    // The map_chunks blob when path names the open map (case and path separators do not matter),
    // otherwise nothing.
    const std::vector<char>* chunksFor(std::string_view path) const;

    // The map's file of that name (end_map::MapFileNames), if it has one.
    const end_map::MapFileRow* fileRow(std::string_view name) const;

    // The map as an END map file: the file's own bytes for an END map, the converted content written
    // canonically (end_map::EndMapWriter) for an EA map. What a save game embeds (7.8).
    std::optional<std::string> fileBytes() const;

  private:
    bool samePath(std::string_view leftPath, std::string_view rightPath) const;

    std::string openMapPath;

    std::optional<end_map::MapContent> mapContent;

    bool fromEndMapFile = false;

    // An END map file's own bytes; empty for a converted EA map until fileBytes() writes them.
    mutable std::optional<std::string> endMapFileBytes;
};

extern EndMap* TheEndMap;
