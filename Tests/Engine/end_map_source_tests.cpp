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

// EndMapSource's paths of an EA map's side files, made from the map's path alone: one test case per function, a
// section per branch. The files are never opened here.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/EaMapSideFilePaths.h"
#include "Common/EndMapSource.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

TEST_CASE("EndMapSource", "[sideFilePaths]") {
    const EndMapSource endMapSource;

    SECTION("a map in its folder: the side files next to it, by the engine's names and separators") {
        const std::optional<EaMapSideFilePaths> eaMapSideFilePaths =
            endMapSource.sideFilePaths("maps\\tournament desert\\tournament desert.map");

        EaMapSideFilePaths expected;
        expected.mapIni = "maps\\tournament desert/map.ini";
        expected.soloIni = "maps\\tournament desert/solo.ini";
        expected.mapStringFile = "maps\\tournament desert\\map.str";
        expected.assetUsage = "maps\\tournament desert\\AssetUsage.txt";
        expected.readme = "maps\\tournament desert\\readme.txt";
        expected.preview = "maps\\tournament desert\\tournament desert.tga";
        REQUIRE(eaMapSideFilePaths == expected);
    }

    SECTION("a map path without a folder: the side files without one") {
        const std::optional<EaMapSideFilePaths> eaMapSideFilePaths = endMapSource.sideFilePaths("desert.map");

        EaMapSideFilePaths expected;
        expected.mapIni = "/map.ini";
        expected.soloIni = "/solo.ini";
        expected.mapStringFile = "\\map.str";
        expected.assetUsage = "\\AssetUsage.txt";
        expected.readme = "\\readme.txt";
        expected.preview = "\\desert.tga";
        REQUIRE(eaMapSideFilePaths == expected);
    }

    SECTION("a path shorter than four characters: no side files, as GameLogic::loadMapINI loaded none") {
        REQUIRE(endMapSource.sideFilePaths("a.m") == std::nullopt);
    }
}

TEST_CASE("EaMapSideFilePaths", "[all]") {
    EaMapSideFilePaths eaMapSideFilePaths;
    eaMapSideFilePaths.mapIni = "a/map.ini";
    eaMapSideFilePaths.soloIni = "a/solo.ini";
    eaMapSideFilePaths.mapStringFile = "a\\map.str";
    eaMapSideFilePaths.assetUsage = "a\\AssetUsage.txt";
    eaMapSideFilePaths.readme = "a\\readme.txt";
    eaMapSideFilePaths.preview = "a\\a.tga";

    // Compared as strings: the Catch2 built on macOS and Windows has no StringMaker for std::string_view to link.
    const std::array<std::string_view, 6> all = eaMapSideFilePaths.all();
    const std::vector<std::string> allPaths(all.begin(), all.end());
    const std::vector<std::string> expected =
        {"a/map.ini", "a/solo.ini", "a\\map.str", "a\\AssetUsage.txt", "a\\readme.txt", "a\\a.tga"};
    REQUIRE(allPaths == expected);
}
