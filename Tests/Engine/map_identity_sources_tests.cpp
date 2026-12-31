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

// MapIdentitySources with the file stamps it is given (MapFileStampsMock): one test case per function, a section per
// branch: the files it stamps (exactly these, no others) and the stamps it answers. The map cache computes a map's
// END identity again only when these stamps changed, so opening the replay list does not read and convert every map
// each time (card 1195: 2.3 s in the replay menu).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/MapIdentitySources.h"

#include "MapFileStampsMock.h"

#include <cstdint>
#include <string>
#include <vector>

namespace {
    using Call = MapFileStampsMock::Call;
    using StampCall = MapFileStampsMock::StampCall;

    MapFileStamp stampOf(const std::string& path, std::int64_t size, std::int64_t timestamp) {
        MapFileStamp mapFileStamp;
        mapFileStamp.path = path;
        mapFileStamp.exists = true;
        mapFileStamp.size = size;
        mapFileStamp.timestamp = timestamp;
        return mapFileStamp;
    }

    MapFileStamp missing(const std::string& path) {
        MapFileStamp mapFileStamp;
        mapFileStamp.path = path;
        return mapFileStamp;
    }
}

TEST_CASE("MapIdentitySources", "[stamps]") {
    MapFileStampsMock mapFileStampsMock;
    const MapIdentitySources mapIdentitySources(mapFileStampsMock);

    SECTION("a map in its folder: the map file, then its side files") {
        const std::string folder = "maps\\tournament desert";
        const std::string mapPath = folder + "\\tournament desert.map";
        mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 120000, 77);
        mapFileStampsMock.stamps[folder + "/map.ini"] = stampOf(folder + "/map.ini", 300, 78);
        mapFileStampsMock.stamps[folder + "\\map.str"] = stampOf(folder + "\\map.str", 40, 79);

        const std::vector<MapFileStamp> stamps = mapIdentitySources.stamps(mapPath);

        const std::vector<Call> expectedCalls = {StampCall{mapPath},
                                                 StampCall{folder + "/map.ini"},
                                                 StampCall{folder + "/solo.ini"},
                                                 StampCall{folder + "\\map.str"},
                                                 StampCall{folder + "\\AssetUsage.txt"},
                                                 StampCall{folder + "\\readme.txt"},
                                                 StampCall{folder + "\\tournament desert.tga"}};
        REQUIRE(mapFileStampsMock.calls == expectedCalls);
        const std::vector<MapFileStamp> expectedStamps = {stampOf(mapPath, 120000, 77),
                                                          stampOf(folder + "/map.ini", 300, 78),
                                                          missing(folder + "/solo.ini"),
                                                          stampOf(folder + "\\map.str", 40, 79),
                                                          missing(folder + "\\AssetUsage.txt"),
                                                          missing(folder + "\\readme.txt"),
                                                          missing(folder + "\\tournament desert.tga")};
        REQUIRE(stamps == expectedStamps);
    }

    SECTION("a path too short for side files: the map file alone") {
        const std::vector<MapFileStamp> stamps = mapIdentitySources.stamps("a.m");

        const std::vector<Call> expectedCalls = {StampCall{"a.m"}};
        REQUIRE(mapFileStampsMock.calls == expectedCalls);
        const std::vector<MapFileStamp> expectedStamps = {missing("a.m")};
        REQUIRE(stamps == expectedStamps);
    }
}

// The reason of the class: the stamps of the same files are equal, and differ when any one file changed, appeared
// or went away (a changed map.ini is another map, END-TRIGGERS-DESIGN.md 7.3). An extra scenario over [stamps].
TEST_CASE("MapIdentitySources: the stamps of changed files", "[stamps]") {
    MapFileStampsMock mapFileStampsMock;
    const MapIdentitySources mapIdentitySources(mapFileStampsMock);
    const std::string folder = "maps\\corridors";
    const std::string mapPath = folder + "\\corridors.endmap";
    mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 2052096, 1000);
    const std::vector<MapFileStamp> before = mapIdentitySources.stamps(mapPath);

    SECTION("nothing changed: the same stamps") {
        REQUIRE(mapIdentitySources.stamps(mapPath) == before);
    }

    SECTION("the map file got another size") {
        mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 2052100, 1000);
        REQUIRE(mapIdentitySources.stamps(mapPath) != before);
    }

    SECTION("the map file got another time") {
        mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 2052096, 1001);
        REQUIRE(mapIdentitySources.stamps(mapPath) != before);
    }

    SECTION("a side file appeared") {
        mapFileStampsMock.stamps[folder + "/map.ini"] = stampOf(folder + "/map.ini", 10, 1002);
        REQUIRE(mapIdentitySources.stamps(mapPath) != before);
    }

    SECTION("the map file went away") {
        mapFileStampsMock.stamps.erase(mapPath);
        REQUIRE(mapIdentitySources.stamps(mapPath) != before);
    }
}
