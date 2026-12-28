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

// LineOfSightQueries over a real pathfinder with a small synthetic grid (TestablePathfinder): one test case per
// function, a section per branch. The lines run along a row of cells, so CellLineWalker visits each cell of the row.
// The queries for a unit (an Object) and those that ask TheAI, TheGameLogic or ThePartitionManager
// (isViewBlockedByObstacle, isAttackViewBlockedByObstacle, circleClipsTallBuilding, the obstacle branch of
// segmentIntersectsTallBuilding, the unit and shore branches of isLinePassable and isLineClearOfShore) get their tests
// when those singletons are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameLogic/Pathfinder/LineOfSightQueries.h"
#include "GameLogic/Pathfinder/PathNode.h"

#include "SyntheticPathfindGrid.h"
#include "TestablePathfinder.h"

#include <memory>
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

    struct PathNodeDeleter {
        void operator()(PathNode* pathNode) const {
            deleteInstance(pathNode);
        }
    };

    std::unique_ptr<PathNode, PathNodeDeleter> makePathNode(const Coord3D& position) {
        std::unique_ptr<PathNode, PathNodeDeleter> pathNode(newInstance(PathNode));
        pathNode->setPosition(&position);
        pathNode->setLayer(LAYER_GROUND);
        return pathNode;
    }

    bool samePosition(const Coord3D& left, const Coord3D& right) {
        return left.x == right.x && left.y == right.y && left.z == right.z;
    }
}

TEST_CASE("LineOfSightQueries", "[isLinePassable]") {
    // 5 cells wide (x 0..4), 3 high (y 0..2). The lines run along the middle row (y 1).
    const Coord3D startWorld = worldPositionInCell(0, 1);
    const Coord3D endWorld = worldPositionInCell(4, 1);

    SECTION("a row of clear ground is passable on the ground") {
        SyntheticPathfindGrid syntheticPathfindGrid({".....", ".....", "....."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        const Bool passable = LineOfSightQueries(*testablePathfinder)
                                  .isLinePassable(nullptr,
                                                  LOCOMOTORSURFACE_GROUND,
                                                  LAYER_GROUND,
                                                  startWorld,
                                                  endWorld,
                                                  false,
                                                  false);

        REQUIRE(passable);
    }

    SECTION("a cell the surfaces cannot cross stops the line: impassable, water for a ground unit, ground for a ship") {
        const auto [rows, acceptableSurfaces] = GENERATE(table<std::vector<std::string>, LocomotorSurfaceTypeMask>({
            {{".....", "..#..", "....."}, LOCOMOTORSURFACE_GROUND},
            {{".....", "..~..", "....."}, LOCOMOTORSURFACE_GROUND},
            {{"~~~~~", "~~.~~", "~~~~~"}, LOCOMOTORSURFACE_WATER},
        }));
        SyntheticPathfindGrid syntheticPathfindGrid(rows);
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        const Bool passable = LineOfSightQueries(*testablePathfinder)
                                  .isLinePassable(nullptr, acceptableSurfaces, LAYER_GROUND, startWorld, endWorld, false, false);

        REQUIRE_FALSE(passable);
    }

    SECTION("a row of water is passable for a ship") {
        SyntheticPathfindGrid syntheticPathfindGrid({"~~~~~", "~~~~~", "~~~~~"});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        const Bool passable = LineOfSightQueries(*testablePathfinder)
                                  .isLinePassable(nullptr, LOCOMOTORSURFACE_WATER, LAYER_GROUND, startWorld, endWorld, false, false);

        REQUIRE(passable);
    }

    SECTION("a pinched cell stops the line unless pinched cells are allowed") {
        SyntheticPathfindGrid syntheticPathfindGrid({".....", ".....", "....."});
        syntheticPathfindGrid.map()[2][1].setPinched(true);
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
        LineOfSightQueries lineOfSightQueries(*testablePathfinder);

        CHECK_FALSE(lineOfSightQueries
                        .isLinePassable(nullptr, LOCOMOTORSURFACE_GROUND, LAYER_GROUND, startWorld, endWorld, false, false));
        REQUIRE(lineOfSightQueries
                    .isLinePassable(nullptr, LOCOMOTORSURFACE_GROUND, LAYER_GROUND, startWorld, endWorld, false, true));
    }

    SECTION("a line that starts outside the grid visits nothing and is passable") {
        SyntheticPathfindGrid syntheticPathfindGrid({".....", "..#..", "....."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        const Bool passable = LineOfSightQueries(*testablePathfinder)
                                  .isLinePassable(nullptr,
                                                  LOCOMOTORSURFACE_GROUND,
                                                  LAYER_GROUND,
                                                  worldPositionInCell(7, 1),
                                                  worldPositionInCell(9, 1),
                                                  false,
                                                  false);

        REQUIRE(passable);
    }
}

TEST_CASE("LineOfSightQueries", "[isLineClearOfShore]") {
    // A ship's row of water right along the shore: only a unit's footprint (an Object) could find it too near.
    SyntheticPathfindGrid syntheticPathfindGrid({".....", "~~~~~", "....."});
    const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
    LineOfSightQueries lineOfSightQueries(*testablePathfinder);
    const Coord3D startWorld = worldPositionInCell(0, 1);
    const Coord3D endWorld = worldPositionInCell(4, 1);

    SECTION("anything but a ship on the ground layer is clear at once") {
        const auto [layer, acceptableSurfaces] = GENERATE(table<PathfindLayerEnum, LocomotorSurfaceTypeMask>({
            {LAYER_WALL, LOCOMOTORSURFACE_WATER},
            {LAYER_GROUND, LOCOMOTORSURFACE_GROUND},
            {LAYER_GROUND, LOCOMOTORSURFACE_WATER | LOCOMOTORSURFACE_GROUND},
            {LAYER_GROUND, LOCOMOTORSURFACE_WATER | LOCOMOTORSURFACE_AIR},
        }));

        REQUIRE(lineOfSightQueries.isLineClearOfShore(nullptr, acceptableSurfaces, layer, startWorld, endWorld));
    }

    SECTION("a ship without a footprint (no object, radius 0) is clear") {
        REQUIRE(lineOfSightQueries.isLineClearOfShore(nullptr, LOCOMOTORSURFACE_WATER, LAYER_GROUND, startWorld, endWorld));
    }
}

TEST_CASE("LineOfSightQueries", "[isGroundPathPassable]") {
    const Coord3D startWorld = worldPositionInCell(1, 1);
    const Coord3D endWorld = worldPositionInCell(4, 1);

    SECTION("a row of clear ground is passable for a footprint of 1 and of 2 cells") {
        const Int pathDiameter = GENERATE(1, 2);
        SyntheticPathfindGrid syntheticPathfindGrid({".....", ".....", "....."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        REQUIRE(LineOfSightQueries(*testablePathfinder)
                    .isGroundPathPassable(false, startWorld, LAYER_GROUND, endWorld, pathDiameter));
    }

    SECTION("an impassable cell on the line stops it") {
        SyntheticPathfindGrid syntheticPathfindGrid({".....", "...#.", "....."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        REQUIRE_FALSE(
            LineOfSightQueries(*testablePathfinder).isGroundPathPassable(false, startWorld, LAYER_GROUND, endWorld, 1));
    }

    SECTION("an impassable cell next to the line stops a footprint of 2 cells, not one of 1") {
        // A footprint of 2 cells at (x, y) covers x-1..x and y-1..y: the cell (3, 0) is under it at (3, 1) and (4, 1).
        SyntheticPathfindGrid syntheticPathfindGrid({".....", ".....", "...#."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
        LineOfSightQueries lineOfSightQueries(*testablePathfinder);

        CHECK(lineOfSightQueries.isGroundPathPassable(false, startWorld, LAYER_GROUND, endWorld, 1));
        REQUIRE_FALSE(lineOfSightQueries.isGroundPathPassable(false, startWorld, LAYER_GROUND, endWorld, 2));
    }

    SECTION("a footprint of 2 cells at the grid's edge leaves it and stops the line") {
        SyntheticPathfindGrid syntheticPathfindGrid({".....", ".....", "....."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);

        REQUIRE_FALSE(LineOfSightQueries(*testablePathfinder)
                          .isGroundPathPassable(false, worldPositionInCell(0, 1), LAYER_GROUND, endWorld, 2));
    }
}

TEST_CASE("LineOfSightQueries", "[segmentIntersectsTallBuilding]") {
    SECTION("a segment over cells with no obstacle meets no tall building and changes nothing") {
        SyntheticPathfindGrid syntheticPathfindGrid({".....", ".....", "....."});
        const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
        const Coord3D fromPosition = worldPositionInCell(0, 1);
        const Coord3D toPosition = worldPositionInCell(4, 2);
        const auto currentNode = makePathNode(fromPosition);
        const auto nextNode = makePathNode(toPosition);
        const Coord3D untouched = {-1.0f, -2.0f, -3.0f};
        Coord3D insertPosition1 = untouched;
        Coord3D insertPosition2 = untouched;
        Coord3D insertPosition3 = untouched;

        const Bool intersects = LineOfSightQueries(*testablePathfinder)
                                    .segmentIntersectsTallBuilding(*currentNode,
                                                                   *nextNode,
                                                                   INVALID_ID,
                                                                   insertPosition1,
                                                                   insertPosition2,
                                                                   insertPosition3);

        CHECK_FALSE(intersects);
        CHECK(samePosition(*currentNode->getPosition(), fromPosition));
        CHECK(samePosition(*nextNode->getPosition(), toPosition));
        CHECK(samePosition(insertPosition1, untouched));
        CHECK(samePosition(insertPosition2, untouched));
        REQUIRE(samePosition(insertPosition3, untouched));
    }
}
