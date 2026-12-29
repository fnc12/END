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

// PathExistenceQueries over a real pathfinder with a small synthetic grid (TestablePathfinder) and real zones
// (PathfindZoneManager calculated on the grid): one test case per function, a section per branch. The terrain's layer
// of each place comes from TerrainLayerLookupMock (the ground), and its call list is checked whole.
// The locomotor set is an empty one: a set with locomotors needs TheLocomotorStore. For the zones it is the same as a
// ground set (only ground, no other surface: the hierarchical zones), but no cell is a valid destination for it, so
// clientSafeQuickDoesPathExist gets only its first branch here. slowDoesPathExist needs a unit with an AI (an Object)
// and gets its test when objects can be made in a test; the broken bridge that joins two places needs a bridge.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameLogic/Pathfinder/PathExistenceQueries.h"

#include "FakePathfindServices.h"
#include "SyntheticPathfindGrid.h"
#include "TerrainLayerLookupMock.h"
#include "TestablePathfinder.h"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {
    // A point inside the cell (cellX, cellY), on the ground.
    Coord3D worldPositionInCell(Int cellX, Int cellY) {
        Coord3D position{};
        position.x = (static_cast<Real>(cellX) + 0.5f) * PATHFIND_CELL_SIZE_F;
        position.y = (static_cast<Real>(cellY) + 0.5f) * PATHFIND_CELL_SIZE_F;
        position.z = 0.0f;
        return position;
    }

    // Open ground, 12 cells wide and high (more than a zone block of 10).
    const std::vector<std::string> openGroundRows(12, std::string(12, '.'));

    // A river from top to bottom parts the west bank (x 0..3) from the east bank (x 8..11).
    const std::vector<std::string> riverRows(12, "....~~~~....");

    // Everything a PathExistenceQueries needs, over the grid drawn by the rows: the pathfinder, the zones calculated on
    // the grid, the grid's layers, the path search and the terrain's layers.
    struct PathExistenceQueriesFixture {
        explicit PathExistenceQueriesFixture(const std::vector<std::string>& rows) :
            syntheticPathfindGrid(rows), testablePathfinder(std::make_unique<TestablePathfinder>(syntheticPathfindGrid)) {
            this->zoneManager.allocateBlocks(this->syntheticPathfindGrid.bounds());
            this->zoneManager.calculateZones(this->syntheticPathfindGrid.map(),
                                             this->syntheticPathfindGrid.layers(),
                                             this->syntheticPathfindGrid.bounds());
        }

        PathExistenceQueries pathExistenceQueries() {
            return PathExistenceQueries(*this->testablePathfinder,
                                        this->zoneManager,
                                        std::span<PathfindLayer, LAYER_LAST + 1>(this->syntheticPathfindGrid.layers(),
                                                                                 LAYER_LAST + 1),
                                        this->fakePathfindServices,
                                        this->terrainLayerLookupMock);
        }

        // Takes the zone off the cell, as a structure placed or removed since the last calculation does.
        void clearZone(Int cellX, Int cellY) {
            this->syntheticPathfindGrid.map()[cellX][cellY].setZone(PathfindZoneManager::UNINITIALIZED_ZONE);
        }

        SyntheticPathfindGrid syntheticPathfindGrid;
        std::unique_ptr<TestablePathfinder> testablePathfinder;
        PathfindZoneManager zoneManager;
        FakePathfindServices fakePathfindServices;
        TerrainLayerLookupMock terrainLayerLookupMock;
        LocomotorSet locomotorSet;
    };

    std::vector<TerrainLayerLookupMock::Call> layerCalls(std::initializer_list<Coord3D> destinations) {
        std::vector<TerrainLayerLookupMock::Call> calls;
        for (const Coord3D& destination: destinations) {
            calls.push_back(TerrainLayerLookupMock::GetLayerForDestinationCall{destination});
        }
        return calls;
    }
}

TEST_CASE("PathExistenceQueries", "[findBrokenBridge]") {
    const Coord3D westBank = worldPositionInCell(1, 5);
    const Coord3D eastBank = worldPositionInCell(10, 5);

    SECTION("places the terrain joins need no bridge") {
        PathExistenceQueriesFixture fixture(openGroundRows);
        ObjectID bridgeID = static_cast<ObjectID>(7);

        const Bool found = fixture.pathExistenceQueries().findBrokenBridge(fixture.locomotorSet, westBank, eastBank, bridgeID);

        CHECK_FALSE(found);
        CHECK(bridgeID == INVALID_ID);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({eastBank, westBank}));
    }

    SECTION("places the river parts, with no broken bridge or one that joins nothing, have none") {
        const Bool layerDestroyed = GENERATE(false, true);
        PathExistenceQueriesFixture fixture(riverRows);
        if (layerDestroyed) {
            // A layer with no cells (no bridge on it) that is broken: it joins no zones.
            fixture.syntheticPathfindGrid.layers()[LAYER_GROUND + 1].setDestroyed(true);
        }
        ObjectID bridgeID = static_cast<ObjectID>(7);

        const Bool found = fixture.pathExistenceQueries().findBrokenBridge(fixture.locomotorSet, westBank, eastBank, bridgeID);

        CHECK_FALSE(found);
        CHECK(bridgeID == INVALID_ID);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({eastBank, westBank}));
    }
}

TEST_CASE("PathExistenceQueries", "[clientSafeQuickDoesPathExist]") {
    SECTION("no path to a destination the locomotors cannot stand on: the start is not looked at") {
        PathExistenceQueriesFixture fixture(openGroundRows);
        const Coord3D from = worldPositionInCell(1, 5);
        const Coord3D to = worldPositionInCell(10, 5);

        const Bool exists = fixture.pathExistenceQueries().clientSafeQuickDoesPathExist(fixture.locomotorSet, from, to);

        CHECK_FALSE(exists);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({to}));
    }
}

TEST_CASE("PathExistenceQueries", "[clientSafeQuickDoesPathExistForUI]") {
    const Coord3D westBank = worldPositionInCell(1, 5);
    const Coord3D eastBank = worldPositionInCell(10, 5);

    SECTION("no path to a cliff") {
        PathExistenceQueriesFixture fixture({"....^^....", "....^^....", "....^^...."});
        const Coord3D cliff = worldPositionInCell(4, 1);

        const Bool exists =
            fixture.pathExistenceQueries().clientSafeQuickDoesPathExistForUI(fixture.locomotorSet, westBank, cliff);

        CHECK_FALSE(exists);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({cliff, westBank}));
    }

    SECTION("a path while a zone at either end is not calculated yet, even across the river") {
        const bool clearFromZone = GENERATE(true, false);
        PathExistenceQueriesFixture fixture(riverRows);
        if (clearFromZone) {
            fixture.clearZone(1, 5);
        } else {
            fixture.clearZone(10, 5);
        }

        const Bool exists =
            fixture.pathExistenceQueries().clientSafeQuickDoesPathExistForUI(fixture.locomotorSet, westBank, eastBank);

        CHECK(exists);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({eastBank, westBank}));
    }

    SECTION("a path between places the terrain joins") {
        PathExistenceQueriesFixture fixture(openGroundRows);

        const Bool exists =
            fixture.pathExistenceQueries().clientSafeQuickDoesPathExistForUI(fixture.locomotorSet, westBank, eastBank);

        CHECK(exists);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({eastBank, westBank}));
    }

    SECTION("no path between places the terrain parts") {
        PathExistenceQueriesFixture fixture(riverRows);

        const Bool exists =
            fixture.pathExistenceQueries().clientSafeQuickDoesPathExistForUI(fixture.locomotorSet, westBank, eastBank);

        CHECK_FALSE(exists);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({eastBank, westBank}));
    }
}

TEST_CASE("PathExistenceQueries", "[quickDoesPathExistWithKnownZones]") {
    const Coord3D westBank = worldPositionInCell(1, 5);
    const Coord3D eastBank = worldPositionInCell(10, 5);

    SECTION("no path while a zone at either end is not calculated yet") {
        const bool clearFromZone = GENERATE(true, false);
        PathExistenceQueriesFixture fixture(openGroundRows);
        if (clearFromZone) {
            fixture.clearZone(1, 5);
        } else {
            fixture.clearZone(10, 5);
        }

        const Bool exists =
            fixture.pathExistenceQueries().quickDoesPathExistWithKnownZones(fixture.locomotorSet, westBank, eastBank);

        CHECK_FALSE(exists);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({westBank, eastBank}));
    }

    SECTION("with both zones known it answers as the UI's check: a path where the terrain joins, none across the river") {
        const auto [rows, expected] = GENERATE_COPY(table<std::vector<std::string>, bool>({
            {openGroundRows, true},
            {riverRows, false},
        }));
        PathExistenceQueriesFixture fixture(rows);

        const Bool exists =
            fixture.pathExistenceQueries().quickDoesPathExistWithKnownZones(fixture.locomotorSet, westBank, eastBank);

        CHECK(static_cast<bool>(exists) == expected);
        REQUIRE(fixture.terrainLayerLookupMock.calls == layerCalls({westBank, eastBank, eastBank, westBank}));
    }
}
