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

#include "range.h"

#include <cstdint>

namespace etg {

    // The trigger language's decimal numbers, type fixed (END-TRIGGERS-DESIGN.md 9.2, END-SANDWORM-PLAN.md 5.5):
    // Q16.16 in the virtual machine's one int32 cell, the value times 2^16, so 1.5 is the cell 98304. Never a
    // float: every computer gets the same bits.
    inline constexpr std::int32_t fixedFractionBits = 16;

    // The cell of 1.0.
    inline constexpr std::int64_t fixedOne = std::int64_t{1} << fixedFractionBits;

    // The most digits after the point a decimal literal may have: 0.0001 is more than one step of Q16.16 (1/65536),
    // so every literal of 4 decimals is its own value and prints back as written.
    inline constexpr std::uint32_t fixedMaximumDecimals = 4;

    // The whole numbers a fixed number holds: an integer literal read as fixed, the argument of fixed(n).
    inline constexpr Range fixedIntegerRange{-32768, 32767};
}
