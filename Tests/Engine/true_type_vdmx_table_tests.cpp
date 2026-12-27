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

#include "WW3D2/TrueTypeVdmxTable.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace {
    // A VDMX table with one ratio record and one group of two sizes: 15 and 16 pixels per em.
    std::vector<std::uint8_t> vdmxTable(std::uint8_t characterSet, std::uint8_t xRatio, std::uint8_t yRatio) {
        return {
            0x00,         0x01,   0x00,   0x01,   0x00, 0x01,  // version 1, one record, one ratio
            characterSet, xRatio, yRatio, yRatio,  // the ratio record
            0x00,         0x0C,  // its group starts at byte 12
            0x00,         0x02,   0x0F,   0x10,  // two entries, sizes 15 to 16
            0x00,         0x0F,   0x00,   0x0E,   0xFF, 0xFD,  // 15 pixels per em: yMax 14, yMin -3
            0x00,         0x10,   0x00,   0x0F,   0xFF, 0xFD,  // 16 pixels per em: yMax 15, yMin -3
        };
    }
}

TEST_CASE("TrueTypeVdmxTable", "[extentFor]") {
    SECTION("the Windows ANSI record of a square pixel") {
        const TrueTypeVdmxTable table(vdmxTable(1, 1, 1));
        const std::optional<TrueTypeVdmxTable::VerticalExtent> extent = table.extentFor(16);
        REQUIRE(extent.has_value());
        REQUIRE(extent->ascent == 15);
        REQUIRE(extent->descent == 3);
    }
    SECTION("a record for any ratio") {
        const TrueTypeVdmxTable table(vdmxTable(1, 0, 0));
        REQUIRE(table.extentFor(15).has_value());
    }
    SECTION("a record of the symbol character set is ignored, as GDI ignores Tahoma's") {
        const TrueTypeVdmxTable table(vdmxTable(0, 1, 1));
        REQUIRE_FALSE(table.extentFor(16).has_value());
    }
    SECTION("a record for another ratio is ignored") {
        const TrueTypeVdmxTable table(vdmxTable(1, 2, 1));
        REQUIRE_FALSE(table.extentFor(16).has_value());
    }
    SECTION("a size the group does not list") {
        const TrueTypeVdmxTable table(vdmxTable(1, 1, 1));
        REQUIRE_FALSE(table.extentFor(17).has_value());
        REQUIRE_FALSE(table.extentFor(14).has_value());
    }
    SECTION("a truncated table") {
        std::vector<std::uint8_t> truncated = vdmxTable(1, 1, 1);
        truncated.resize(20);
        REQUIRE_FALSE(TrueTypeVdmxTable(truncated).extentFor(16).has_value());
    }
}
