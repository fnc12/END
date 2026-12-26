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

// One entry of a map object's objectContents (ObjectContentsParser): a thing template and how many objects of it the
// map load puts inside the object.

#include <cstdint>
#include <string>

namespace end_map {

    struct ObjectContentsEntry {
        std::string templateName;
        std::int64_t count = 0;

        bool operator==(const ObjectContentsEntry&) const = default;
    };
}
