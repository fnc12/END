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

// The text of the map object property objectContents: the objects the map load creates inside a container (a
// Firebase, a Bunker, a Tunnel Network, a transport), with the container's team. Entries separated by ';', each a
// thing template name and a count separated by ':', e.g. "AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1".
// A name is any text without ':', ';' or white space; a count is a number from 1 to maximumCount without leading
// zeros. An empty text has no entries. The same template may be listed more than once. Whether the container takes
// them (its contain module, ContainMax) is the engine's to check.

#include "object_contents_list.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class ObjectContentsParser {
      public:
        static constexpr std::string_view propertyName = "objectContents";
        static constexpr char entrySeparator = ';';
        static constexpr char countSeparator = ':';
        static constexpr std::int64_t maximumCount = 99;

        // The entries of the text, or the first problem of its format.
        ObjectContentsList parse(std::string_view text) const;

      private:
        // One entry's text; the entry, or nothing and the problem.
        std::optional<ObjectContentsEntry> parseEntry(std::string_view entryText, std::string& problem) const;

        // A count's text: 1 to maximumCount, digits only, no leading zero; nothing when it is not one.
        std::optional<std::int64_t> parseCount(std::string_view countText) const;
    };
}
