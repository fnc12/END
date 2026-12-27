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

#include <catch2/catch_test_macros.hpp>

#include "WW3D2/SfntTableReader.h"

#include <array>
#include <cstdint>
#include <optional>

namespace {
    constexpr std::array<std::uint8_t, 3> tableBytes = {0x12, 0xFF, 0xFE};
}

TEST_CASE("SfntTableReader", "[uint8At]") {
    const SfntTableReader reader(tableBytes);
    SECTION("inside the table") {
        REQUIRE(reader.uint8At(1) == std::optional<std::uint8_t>(0xFF));
    }
    SECTION("past the end") {
        REQUIRE(reader.uint8At(3) == std::nullopt);
    }
}

TEST_CASE("SfntTableReader", "[uint16At]") {
    const SfntTableReader reader(tableBytes);
    SECTION("big-endian") {
        REQUIRE(reader.uint16At(0) == std::optional<std::uint16_t>(0x12FF));
    }
    SECTION("the second byte past the end") {
        REQUIRE(reader.uint16At(2) == std::nullopt);
    }
}

TEST_CASE("SfntTableReader", "[int16At]") {
    const SfntTableReader reader(tableBytes);
    SECTION("negative") {
        REQUIRE(reader.int16At(1) == std::optional<std::int16_t>(-2));
    }
    SECTION("past the end") {
        REQUIRE(reader.int16At(2) == std::nullopt);
    }
}
