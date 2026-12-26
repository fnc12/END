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

// A map object's objectContents as ObjectContentsParser reads it: its entries in the text's order, or, when the text
// breaks the format, no entries and the problem.

#include "object_contents_entry.h"

#include <string>
#include <vector>

namespace end_map {

    struct ObjectContentsList {
        std::vector<ObjectContentsEntry> entries;
        // Empty when the text is valid.
        std::string problem;

        bool operator==(const ObjectContentsList&) const = default;
    };
}
