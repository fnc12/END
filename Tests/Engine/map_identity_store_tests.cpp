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

// MapIdentityStore with a file of the system's temporary folder: one test case per function, a section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/MapIdentityStore.h"

#include "TemporaryFile.h"

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

namespace {
    MapIdentityText::Records oneMap() {
        MapIdentityRecord record;
        record.mapPath = "maps\\corridors\\corridors.endmap";
        record.crc = 7;
        record.size = 2052096;
        MapFileStamp mapFileStamp;
        mapFileStamp.path = record.mapPath;
        mapFileStamp.exists = true;
        mapFileStamp.size = 2052096;
        mapFileStamp.timestamp = 42;
        record.sources = {mapFileStamp};
        MapIdentityText::Records records;
        records[record.mapPath] = record;
        return records;
    }
}

TEST_CASE("MapIdentityStore", "[save]") {
    const TemporaryFile temporaryFile("map_identity_store_save.txt");

    SECTION("a file and a build: the text of the records, and the same build loads them") {
        const MapIdentityStore mapIdentityStore(std::filesystem::path(temporaryFile.path()), "abc1234 2 6");

        REQUIRE(mapIdentityStore.save(oneMap()));

        const MapIdentityText mapIdentityText;
        std::ifstream stream(temporaryFile.path(), std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        REQUIRE(text == mapIdentityText.write("abc1234 2 6", oneMap()));
        REQUIRE_FALSE(std::filesystem::exists(temporaryFile.path() + ".tmp"));
    }

    SECTION("no cache directory: nothing written") {
        const MapIdentityStore mapIdentityStore(std::nullopt, "abc1234 2 6");

        REQUIRE_FALSE(mapIdentityStore.save(oneMap()));
    }

    SECTION("a build with changes not committed (no build): nothing written") {
        const MapIdentityStore mapIdentityStore(std::filesystem::path(temporaryFile.path()), "");

        REQUIRE_FALSE(mapIdentityStore.save(oneMap()));
        REQUIRE_FALSE(std::filesystem::exists(temporaryFile.path()));
    }
}

TEST_CASE("MapIdentityStore", "[load]") {
    const TemporaryFile temporaryFile("map_identity_store_load.txt");

    SECTION("the file this build saved: its records") {
        const MapIdentityStore mapIdentityStore(std::filesystem::path(temporaryFile.path()), "abc1234 2 6");
        REQUIRE(mapIdentityStore.save(oneMap()));

        REQUIRE(mapIdentityStore.load() == oneMap());
    }

    SECTION("the file another build saved: no records") {
        const MapIdentityStore otherBuild(std::filesystem::path(temporaryFile.path()), "def5678 2 6");
        REQUIRE(otherBuild.save(oneMap()));
        const MapIdentityStore mapIdentityStore(std::filesystem::path(temporaryFile.path()), "abc1234 2 6");

        REQUIRE(mapIdentityStore.load().empty());
    }

    SECTION("no file yet: no records") {
        const MapIdentityStore mapIdentityStore(std::filesystem::path(temporaryFile.path()), "abc1234 2 6");

        REQUIRE(mapIdentityStore.load().empty());
    }

    SECTION("no cache directory or no build: no records") {
        const MapIdentityStore saving(std::filesystem::path(temporaryFile.path()), "abc1234 2 6");
        REQUIRE(saving.save(oneMap()));

        REQUIRE(MapIdentityStore(std::nullopt, "abc1234 2 6").load().empty());
        REQUIRE(MapIdentityStore(std::filesystem::path(temporaryFile.path()), "").load().empty());
    }
}
