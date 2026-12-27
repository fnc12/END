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
#include <catch2/generators/catch_generators_adapters.hpp>

#include "WW3D2/GdiCoverageCurve.h"

#include <cstdint>
#include <tuple>

TEST_CASE("GdiCoverageCurve", "[gdiLevel]") {
    SECTION("a pixel the outline only grazes stays empty") {
        const int coverage = GENERATE(0, 1, 26);
        REQUIRE(GdiCoverageCurve::gdiLevel(static_cast<std::uint8_t>(coverage)) == 0);
    }
    SECTION("each threshold") {
        const auto [coverage, level] = GENERATE(table<int, int>({
            {27, 104},
            {41, 104},
            {42, 124},
            {100, 167},
            {130, 178},
            {131, 199},
            {208, 225},
            {209, 255},
            {255, 255},
        }));
        REQUIRE(GdiCoverageCurve::gdiLevel(static_cast<std::uint8_t>(coverage)) == level);
    }
}
