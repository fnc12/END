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
#include <limits>

namespace etg {

    // A point of the map in whole world units (END-SANDWORM-PLAN.md 5.1): x and y each a signed 16-bit number,
    // packed in the virtual machine's one cell, x in the high half and y in the low half. The language does no
    // arithmetic on it; == compares the cells. A real point has its coordinates in minimumCoordinate ..
    // maximumCoordinate (the playable area and the border of the largest maps fit many times over); the one value
    // below them, x = y = INT16_MIN, is no_position() (noPositionValue): no point of any map.
    struct Position {
        static constexpr std::int16_t minimumCoordinate = std::numeric_limits<std::int16_t>::min() + 1;
        static constexpr std::int16_t maximumCoordinate = std::numeric_limits<std::int16_t>::max();

        std::int16_t x = 0;
        std::int16_t y = 0;

        // The real point of these whole world units, each clamped into minimumCoordinate .. maximumCoordinate.
        static constexpr Position clamped(std::int64_t wholeX, std::int64_t wholeY) {
            return Position{clampedCoordinate(wholeX), clampedCoordinate(wholeY)};
        }

        // The point a cell holds (the inverse of cell()).
        static constexpr Position ofCell(std::int32_t cell) {
            const auto bits = static_cast<std::uint32_t>(cell);
            return Position{static_cast<std::int16_t>(static_cast<std::uint16_t>(bits >> 16)),
                            static_cast<std::int16_t>(static_cast<std::uint16_t>(bits & 0xFFFFu))};
        }

        // The cell of the point: x's 16 bits, then y's.
        constexpr std::int32_t cell() const {
            const auto highBits = static_cast<std::uint32_t>(static_cast<std::uint16_t>(this->x)) << 16;
            const auto lowBits = static_cast<std::uint32_t>(static_cast<std::uint16_t>(this->y));
            return static_cast<std::int32_t>(highBits | lowBits);  // modular since C++20
        }

        bool operator==(const Position&) const = default;

      private:
        static constexpr std::int16_t clampedCoordinate(std::int64_t coordinate) {
            if (coordinate < minimumCoordinate) {
                return minimumCoordinate;
            }
            if (coordinate > maximumCoordinate) {
                return maximumCoordinate;
            }
            return static_cast<std::int16_t>(coordinate);
        }
    };

    // The value of no_position(): the cell of x = y = INT16_MIN, outside every real point.
    inline constexpr std::int32_t noPositionValue =
        Position{std::numeric_limits<std::int16_t>::min(), std::numeric_limits<std::int16_t>::min()}.cell();
}
