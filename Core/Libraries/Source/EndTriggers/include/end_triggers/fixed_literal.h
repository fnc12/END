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

#include <cstdint>

namespace etg {

    // A decimal number written in the text: 1.5, -0.25, 2.0 (type fixed). The value is the Q16.16 cell
    // (fixed_point.h) the parser read from the digits, never through a float.
    struct FixedLiteral {
        std::int32_t value = 0;

        bool operator==(const FixedLiteral&) const = default;
    };
}
