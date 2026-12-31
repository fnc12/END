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

// MapIdentityCheck with the file stamps it is given (MapFileStampsMock): a section per branch, what it answers and
// the files it stamps. The defect of card 1195: every opening of the replay list (Save Replay at the end of a match,
// Load Replay, the exit of a replay) computed the END identity of every map again, 2.3 s on the Mac. Before the fix
// MapCache forgot the identities at each update, which is the "first check after an update" section answering
// compute; now it answers keep while no file changed.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/MapIdentityCheck.h"
#include "Common/MapIdentityRecord.h"
#include "Common/MapIdentitySources.h"
#include "Common/MapIdentityStore.h"

#include "MapFileStampsMock.h"
#include "TemporaryFile.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace {
    using Action = MapIdentityCheck::Action;

    const std::string folder = "maps\\corridors";
    const std::string mapPath = folder + "\\corridors.map";
    const std::string mapIni = folder + "/map.ini";

    MapFileStamp stampOf(const std::string& path, std::int64_t size, std::int64_t timestamp) {
        MapFileStamp mapFileStamp;
        mapFileStamp.path = path;
        mapFileStamp.exists = true;
        mapFileStamp.size = size;
        mapFileStamp.timestamp = timestamp;
        return mapFileStamp;
    }

    MapIdentityRecord recordOf(const std::vector<MapFileStamp>& sources) {
        MapIdentityRecord record;
        record.mapPath = mapPath;
        record.sources = sources;
        record.crc = 7;
        record.size = 2052096;
        return record;
    }
}

TEST_CASE("MapIdentityCheck", "[check]") {
    MapFileStampsMock mapFileStampsMock;
    mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 120000, 77);
    mapFileStampsMock.stamps[mapIni] = stampOf(mapIni, 300, 78);
    const MapIdentitySources mapIdentitySources(mapFileStampsMock);
    const MapIdentityCheck mapIdentityCheck(mapIdentitySources);
    const std::vector<MapFileStamp> sources = mapIdentitySources.stamps(mapPath);
    const size_t stampsPerCheck = mapFileStampsMock.calls.size();
    mapFileStampsMock.calls.clear();

    SECTION("never computed, nothing stored: compute, the stamps kept") {
        MapIdentityCheck::State state;

        REQUIRE(mapIdentityCheck.check(mapPath, state, nullptr) == Action::compute);
        REQUIRE(state.checked);
        REQUIRE(state.sources == sources);
        REQUIRE(mapFileStampsMock.calls.size() == stampsPerCheck);
    }

    SECTION("checked since the update: keep, no file stamped") {
        MapIdentityCheck::State state;
        state.checked = true;
        state.sources = sources;

        REQUIRE(mapIdentityCheck.check(mapPath, state, nullptr) == Action::keep);
        REQUIRE(mapFileStampsMock.calls.empty());
    }

    SECTION("the first check after an update, the same files: keep") {
        MapIdentityCheck::State state;
        state.sources = sources;

        REQUIRE(mapIdentityCheck.check(mapPath, state, nullptr) == Action::keep);
        REQUIRE(state.checked);
        REQUIRE(state.sources == sources);
        REQUIRE(mapFileStampsMock.calls.size() == stampsPerCheck);
    }

    SECTION("the first check after an update, map.ini changed: compute, the new stamps kept") {
        MapIdentityCheck::State state;
        state.sources = sources;
        mapFileStampsMock.stamps[mapIni] = stampOf(mapIni, 301, 90);

        REQUIRE(mapIdentityCheck.check(mapPath, state, nullptr) == Action::compute);
        REQUIRE(state.sources == mapIdentitySources.stamps(mapPath));
        REQUIRE(state.sources != sources);
    }

    SECTION("the first check after an update, map.ini deleted: compute") {
        MapIdentityCheck::State state;
        state.sources = sources;
        mapFileStampsMock.stamps.erase(mapIni);

        REQUIRE(mapIdentityCheck.check(mapPath, state, nullptr) == Action::compute);
    }

    SECTION("never computed, stored from the same files: take the stored one") {
        MapIdentityCheck::State state;
        const MapIdentityRecord record = recordOf(sources);

        REQUIRE(mapIdentityCheck.check(mapPath, state, &record) == Action::takeStored);
        REQUIRE(state.sources == sources);
    }

    SECTION("never computed, stored from files that changed since: compute") {
        MapIdentityCheck::State state;
        const MapIdentityRecord record = recordOf(sources);
        mapFileStampsMock.stamps[mapIni] = stampOf(mapIni, 301, 90);

        REQUIRE(mapIdentityCheck.check(mapPath, state, &record) == Action::compute);
    }

    SECTION("changed since computed in this run, stored from the old files: compute, not the stored one") {
        MapIdentityCheck::State state;
        state.sources = sources;
        const MapIdentityRecord record = recordOf(sources);
        mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 120004, 95);

        REQUIRE(mapIdentityCheck.check(mapPath, state, &record) == Action::compute);
    }
}

// The record of another build is never taken: MapIdentityStore loads none from the file it wrote, so the check has
// nothing stored. An extra scenario over [check].
TEST_CASE("MapIdentityCheck: a record of another build", "[check]") {
    const TemporaryFile temporaryFile("map_identity_check_other_build.txt");
    MapFileStampsMock mapFileStampsMock;
    mapFileStampsMock.stamps[mapPath] = stampOf(mapPath, 120000, 77);
    const MapIdentitySources mapIdentitySources(mapFileStampsMock);
    const MapIdentityCheck mapIdentityCheck(mapIdentitySources);
    MapIdentityText::Records records;
    records[mapPath] = recordOf(mapIdentitySources.stamps(mapPath));
    REQUIRE(MapIdentityStore(std::filesystem::path(temporaryFile.path()), "def5678 2 6").save(records));

    const MapIdentityText::Records loaded =
        MapIdentityStore(std::filesystem::path(temporaryFile.path()), "abc1234 2 6").load();
    const auto found = loaded.find(mapPath);
    const MapIdentityRecord* stored = found == loaded.end() ? nullptr : &found->second;
    MapIdentityCheck::State state;

    REQUIRE(stored == nullptr);
    REQUIRE(mapIdentityCheck.check(mapPath, state, stored) == Action::compute);
}
