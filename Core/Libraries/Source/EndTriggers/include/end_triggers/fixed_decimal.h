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
#include <optional>
#include <string>
#include <string_view>

namespace etg {

    // The text of a decimal literal and its Q16.16 cell (fixed_point.h), with integers only: no float, no strtod,
    // so every platform reads and writes the same. A literal is digits, '.', digits ("12.25"); its fraction is
    // rounded to the nearest 1/65536 (no literal of up to 4 decimals lies halfway).
    class FixedDecimal {
      public:
        // The digits after the point of a literal ("12.250": 3).
        std::uint32_t decimalCount(std::string_view digitsText) const;

        // The cell of a literal written with a minus before it or not; none when it has more than
        // fixedMaximumDecimals decimals or lies outside -32768.0 .. 32767.9999.
        std::optional<std::int32_t> read(std::string_view digitsText, bool negative) const;

        // The shortest literal of at least one decimal that reads back to the cell: "1.5", "-0.25", "2.0". A cell
        // no literal of 4 decimals reads to (only a tree built in code has one) gets the nearest of 4 decimals.
        std::string write(std::int32_t value) const;

      private:
        // The digits of a fraction (0 .. 65535, in 1/65536) to scale (10, 100, ...),
        // rounded to the nearest: 32768 to 10 gives 5.
        std::int64_t nearestDigits(std::int64_t fraction, std::int64_t scale) const;

        // The fraction digits over scale stand for, rounded to the nearest 1/65536: 5 over 10 gives 32768.
        std::int64_t fractionOf(std::int64_t digits, std::int64_t scale) const;
    };
}
