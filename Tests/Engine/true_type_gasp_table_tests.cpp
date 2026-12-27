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
#include <catch2/generators/catch_generators.hpp>

#include "WW3D2/TrueTypeGaspTable.h"

#include <cstdint>
#include <vector>

namespace {
    // Arial's table on Windows 11: grey up to 8 pixels per em, black and white up to 17, grey above.
    const std::vector<std::uint8_t> arialGasp = {
        0x00,
        0x01,
        0x00,
        0x03,
        0x00,
        0x08,
        0x00,
        0x0A,
        0x00,
        0x11,
        0x00,
        0x05,
        0xFF,
        0xFF,
        0x00,
        0x0F,
    };
}

TEST_CASE("TrueTypeGaspTable", "[isAntialiased]") {
    SECTION("a grey range") {
        const int pixelsPerEm = GENERATE(6, 8, 18, 40);
        REQUIRE(TrueTypeGaspTable(arialGasp).isAntialiased(pixelsPerEm));
    }
    SECTION("the black and white range") {
        const int pixelsPerEm = GENERATE(9, 16, 17);
        REQUIRE_FALSE(TrueTypeGaspTable(arialGasp).isAntialiased(pixelsPerEm));
    }
    SECTION("past the last range") {
        const std::vector<std::uint8_t> blackAndWhiteToTwenty = {0x00, 0x01, 0x00, 0x01, 0x00, 0x14, 0x00, 0x01};
        REQUIRE(TrueTypeGaspTable(blackAndWhiteToTwenty).isAntialiased(21));
    }
    SECTION("no table") {
        REQUIRE(TrueTypeGaspTable({}).isAntialiased(12));
    }
    SECTION("a truncated range is ignored") {
        const std::vector<std::uint8_t> truncated = {0x00, 0x01, 0x00, 0x01, 0x00, 0x14, 0x00};
        REQUIRE(TrueTypeGaspTable(truncated).isAntialiased(12));
    }
}
