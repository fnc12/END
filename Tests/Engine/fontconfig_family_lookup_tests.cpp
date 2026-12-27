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

#include "FontconfigTestConfiguration.h"

#include "WW3D2/FontconfigFamilyLookup.h"

#include <optional>
#include <string>

TEST_CASE("FontconfigFamilyLookup", "[findFontFile]") {
    const FontconfigTestConfiguration fontconfigTestConfiguration;
    const FontconfigFamilyLookup lookup;
    SECTION("a family no font has") {
        REQUIRE_FALSE(lookup.findFontFile("No Such Family 12345", false).has_value());
    }
    SECTION("an installed family, regular and bold") {
        const std::optional<std::string> regular = lookup.findFontFile("Arial", false);
        if (!regular) {
            SKIP("Arial is not installed");
        }
        const std::optional<std::string> bold = lookup.findFontFile("Arial", true);
        REQUIRE(bold.has_value());
        REQUIRE(*bold != *regular);
    }
}
