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

// MapIdentityText: one test case per function, a section per branch. The text MapIdentityStore keeps between runs
// of the game; what does not read gives no records, so an identity is computed again rather than trusted.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/MapIdentityText.h"

#include <cstdint>
#include <string>

namespace {
    MapFileStamp stampOf(const std::string& path, bool exists, std::int64_t size, std::int64_t timestamp) {
        MapFileStamp mapFileStamp;
        mapFileStamp.path = path;
        mapFileStamp.exists = exists;
        mapFileStamp.size = size;
        mapFileStamp.timestamp = timestamp;
        return mapFileStamp;
    }

    MapIdentityText::Records twoMaps() {
        MapIdentityRecord desert;
        desert.mapPath = "maps\\tournament desert\\tournament desert.map";
        desert.crc = 0xFFFFFFFFu;
        desert.size = 123456;
        desert.sources = {stampOf(desert.mapPath, true, 120000, 133000000000000000),
                          stampOf("maps\\tournament desert/map.ini", false, 0, 0)};
        MapIdentityRecord corridors;
        corridors.mapPath = "maps\\corridors\\corridors.endmap";
        corridors.crc = 7;
        corridors.size = 2052096;
        corridors.sources = {stampOf(corridors.mapPath, true, 2052096, 42)};
        MapIdentityText::Records records;
        records[desert.mapPath] = desert;
        records[corridors.mapPath] = corridors;
        return records;
    }
}

TEST_CASE("MapIdentityText", "[write]") {
    const MapIdentityText mapIdentityText;

    SECTION("the build's line, then a map line and its file lines per map") {
        MapIdentityText::Records records;
        MapIdentityRecord corridors;
        corridors.mapPath = "maps\\corridors\\corridors.endmap";
        corridors.crc = 7;
        corridors.size = 2052096;
        corridors.sources = {stampOf(corridors.mapPath, true, 2052096, 42),
                             stampOf("maps\\corridors/map.ini", false, 0, 0)};
        records[corridors.mapPath] = corridors;

        REQUIRE(mapIdentityText.write("abc1234 2 6", records) ==
                "END map identities 1\tabc1234 2 6\n"
                "map\tmaps\\corridors\\corridors.endmap\t7\t2052096\t2\n"
                "file\tmaps\\corridors\\corridors.endmap\t1\t2052096\t42\n"
                "file\tmaps\\corridors/map.ini\t0\t0\t0\n");
    }

    SECTION("a map with a tab or a line break in a path is left out") {
        const std::string badPath = GENERATE(std::string("maps\\a\tb.map"), std::string("maps\\a\nb.map"));
        const bool inSources = GENERATE(false, true);
        MapIdentityRecord record;
        record.mapPath = inSources ? "maps\\a\\a.map" : badPath;
        record.sources = {stampOf(badPath, true, 1, 1)};
        MapIdentityText::Records records;
        records[record.mapPath] = record;

        REQUIRE(mapIdentityText.write("b", records) == "END map identities 1\tb\n");
    }
}

TEST_CASE("MapIdentityText", "[read]") {
    const MapIdentityText mapIdentityText;
    const MapIdentityText::Records records = twoMaps();
    const std::string text = mapIdentityText.write("abc1234 2 6", records);

    SECTION("the text of the same build: the records written") {
        REQUIRE(mapIdentityText.read("abc1234 2 6", text) == records);
    }

    SECTION("the text of another build: no records") {
        REQUIRE(mapIdentityText.read("def5678 2 6", text).empty());
    }

    SECTION("an empty text: no records") {
        REQUIRE(mapIdentityText.read("abc1234 2 6", "").empty());
    }

    SECTION("a text that does not read: no records") {
        const std::string damaged = GENERATE(
            std::string("END map identities 1\tb\nmap\tm\t7\t9\n"),  // a field missing
            std::string("END map identities 1\tb\nmap\tm\tseven\t9\t0\n"),  // not a number
            std::string("END map identities 1\tb\nmap\tm\t7\t9\t2\nfile\tm\t1\t9\t1\n"),  // a file line missing
            std::string("END map identities 1\tb\nmap\tm\t7\t9\t1\nfile\tm\t2\t9\t1\n"),  // neither there nor not
            std::string("END map identities 1\tb\nmap\tm\t7\t9\t1\nmap\tm\t1\t9\t1\n"),  // not a file line
            std::string("END map identities 1\tb\nmap\tm\t99999999999\t9\t0\n"));  // CRC too big
        REQUIRE(mapIdentityText.read("b", damaged).empty());
    }
}
