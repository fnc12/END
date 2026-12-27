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

// The trigger language's positions (END-SANDWORM-PLAN.md 5.1, 6.2): a point of the map packed in one cell, the
// no_position() value outside every real point, and distance, an exact integer square root.
#include "end_triggers/arithmetic.h"
#include "end_triggers/position.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdint>
#include <limits>

using namespace etg;

TEST_CASE("Position", "[clamped]") {
    SECTION("a point of the map keeps its whole world units") {
        const auto [wholeX, wholeY] =
            GENERATE(table<std::int64_t, std::int64_t>({{0, 0}, {1234, 567}, {-300, 6300}, {-32767, 32767}}));
        const Position position = Position::clamped(wholeX, wholeY);
        CHECK(position.x == wholeX);
        CHECK(position.y == wholeY);
    }
    SECTION("a coordinate outside 16 bits is clamped to the nearest real one, never to no_position()'s") {
        CHECK(Position::clamped(-40000, 40000) == Position{Position::minimumCoordinate, Position::maximumCoordinate});
        CHECK(Position::clamped(std::numeric_limits<std::int16_t>::min(), 0) ==
              Position{Position::minimumCoordinate, 0});
        CHECK(Position::clamped(-32768, -32768).cell() != noPositionValue);
    }
}

TEST_CASE("Position", "[cell]") {
    SECTION("x is the high half of the cell, y the low half") {
        CHECK(Position{1, 2}.cell() == 0x00010002);
        CHECK(Position{-1, 0}.cell() == static_cast<std::int32_t>(0xFFFF0000u));
        CHECK(Position{0, -1}.cell() == 0x0000FFFF);
    }
    SECTION("no_position() is the cell of x = y = INT16_MIN") {
        CHECK(noPositionValue == static_cast<std::int32_t>(0x80008000u));
    }
}

TEST_CASE("Position", "[ofCell]") {
    const auto [x, y] =
        GENERATE(table<std::int16_t, std::int16_t>({{0, 0}, {1234, -567}, {-32767, 32767}, {32767, -32767}, {-1, -1}}));
    const Position position{x, y};
    CHECK(Position::ofCell(position.cell()) == position);
}

TEST_CASE("Arithmetic", "[distance]") {
    const Arithmetic arithmetic;
    SECTION("the 2D distance rounded down, the same as the square root of the exact square") {
        const auto [fromX, fromY, toX, toY, expected] =
            GENERATE(table<std::int16_t, std::int16_t, std::int16_t, std::int16_t, std::int32_t>(
                {{0, 0, 0, 0, 0},
                 {0, 0, 3, 4, 5},
                 {10, 10, 13, 14, 5},
                 {0, 0, 1, 1, 1},  // 1.414...
                 {0, 0, 10, 10, 14},  // 14.142...
                 {800, 700, 0, 0, 1063},  // 1063.014...
                 {-100, -100, 100, 100, 282},
                 {0, 0, 0, -9999, 9999}}));
        const std::int32_t distance = arithmetic.distance(Position{fromX, fromY}.cell(), Position{toX, toY}.cell());
        CHECK(distance == expected);
        CHECK(arithmetic.distance(Position{toX, toY}.cell(), Position{fromX, fromY}.cell()) == expected);
    }
    SECTION("the largest distance, opposite corners of the real points, fits an integer") {
        const std::int32_t cornerToCorner =
            arithmetic.distance(Position{Position::minimumCoordinate, Position::minimumCoordinate}.cell(),
                                Position{Position::maximumCoordinate, Position::maximumCoordinate}.cell());
        CHECK(cornerToCorner == 92679);  // 65534 * sqrt(2) = 92679.55...
        const std::int64_t root = cornerToCorner;
        CHECK(root * root <= std::int64_t{2} * 65534 * 65534);
        CHECK((root + 1) * (root + 1) > std::int64_t{2} * 65534 * 65534);
    }
    SECTION("every root of perfect squares and their neighbours is exact") {
        const std::int16_t x = GENERATE(as<std::int16_t>{}, 1, 2, 3, 99, 100, 101, 4095, 4096, 23170, 32767);
        CHECK(arithmetic.distance(Position{0, 0}.cell(), Position{x, 0}.cell()) == x);
        const std::int32_t diagonal = arithmetic.distance(Position{0, 0}.cell(), Position{x, x}.cell());
        const std::int64_t square = std::int64_t{2} * x * x;
        CHECK(std::int64_t{diagonal} * diagonal <= square);
        CHECK((std::int64_t{diagonal} + 1) * (std::int64_t{diagonal} + 1) > square);
    }
    SECTION("with no_position() on either side it is -1") {
        const Position point{10, 20};
        CHECK(arithmetic.distance(noPositionValue, point.cell()) == -1);
        CHECK(arithmetic.distance(point.cell(), noPositionValue) == -1);
        CHECK(arithmetic.distance(noPositionValue, noPositionValue) == -1);
    }
    static_assert(Arithmetic{}.distance(Position{0, 0}.cell(), Position{3, 4}.cell()) == 5);
}
