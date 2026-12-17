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

// GeneralsX @feature fnc12 08/12/2026 One entry of a Valve KeyValues text file (Steam's libraryfolders.vdf and
// appmanifest_<app>.acf): a key with either a text or a block of entries. Read by ValveDataReader.
// Standalone (no engine types): Tests/Catch2/game_data_locator_tests.cpp.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct ValveDataNode {
    std::string key;
    std::variant<std::string, std::vector<ValveDataNode>> value;

    // The first entry of this block with that key (keys compare without case, as Steam reads them); null when this
    // is a text or has no such entry.
    const ValveDataNode* child(std::string_view childKey) const;

    // The entries of this block (empty for a text).
    const std::vector<ValveDataNode>& children() const;

    // The text of this entry; nullopt for a block.
    std::optional<std::string_view> text() const;
};
