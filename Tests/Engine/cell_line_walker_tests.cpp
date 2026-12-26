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

// CellLineWalker over a real pathfinder with a small synthetic grid (TestablePathfinder): one test case per function,
// a section per branch. Which cells a line visits, in which order, with which previous cell, and how the visitor's
// answer or the grid's edge ends the walk (the cells are those of Pathfinder::getCell: &map[x][y] on the ground).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameLogic/Pathfinder/CellLineWalker.h"

#include "CellAlongLineProcMock.h"
#include "SyntheticPathfindGrid.h"
#include "TestablePathfinder.h"

#include <memory>
#include <string>
#include <vector>

namespace {
    using Call = CellAlongLineProcMock::Call;
    using VisitCellCall = CellAlongLineProcMock::VisitCellCall;

    // 5 cells wide (x 0..4), 3 high (y 0..2), all clear ground.
    const std::vector<std::string> openGroundRows = {".....", ".....", "....."};

    ICoord2D cellCoordinates(Int cellX, Int cellY) {
        ICoord2D cell{};
        cell.x = cellX;
        cell.y = cellY;
        return cell;
    }

    // A point inside the cell (cellX, cellY), on the ground.
    Coord3D worldPositionInCell(Real cellX, Real cellY) {
        Coord3D position{};
        position.x = (cellX + 0.5f) * PATHFIND_CELL_SIZE_F;
        position.y = (cellY + 0.5f) * PATHFIND_CELL_SIZE_F;
        position.z = 0.0f;
        return position;
    }

    // The visits of a walk through the given cells: each with the one before it (null before the first).
    std::vector<Call> visitsThrough(SyntheticPathfindGrid& syntheticPathfindGrid,
                                    Pathfinder* pathfinder,
                                    const std::vector<ICoord2D>& cells) {
        std::vector<Call> visits;
        PathfindCell* from = nullptr;
        for (const ICoord2D& cell : cells) {
            PathfindCell* to = &syntheticPathfindGrid.map()[cell.x][cell.y];
            visits.push_back(VisitCellCall{pathfinder, from, to, cell.x, cell.y});
            from = to;
        }
        return visits;
    }
}

TEST_CASE("CellLineWalker", "[visitCellsAlongLine]") {
    SyntheticPathfindGrid syntheticPathfindGrid(openGroundRows);
    const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
    CellLineWalker cellLineWalker(*testablePathfinder);
    CellAlongLineProcMock cellAlongLineProcMock;
    const auto visitor = [&cellAlongLineProcMock](PathfindCell* from, PathfindCell* to, Int toX, Int toY) {
        return cellAlongLineProcMock.visitCell(nullptr, from, to, toX, toY);
    };

    SECTION("x is the major axis: a step along x each time, the minor step to y visited on its own first") {
        // The last minor step leaves the grid (y 3): the walk ends there with 0.
        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(0, 0), cellCoordinates(4, 2), LAYER_GROUND, visitor);

        CHECK(result == 0);
        const std::vector<Call> expectedCalls = visitsThrough(syntheticPathfindGrid,
                                                              nullptr,
                                                              {cellCoordinates(0, 0),
                                                               cellCoordinates(0, 1),
                                                               cellCoordinates(1, 1),
                                                               cellCoordinates(2, 1),
                                                               cellCoordinates(2, 2),
                                                               cellCoordinates(3, 2),
                                                               cellCoordinates(4, 2)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }

    SECTION("y is the major axis, both decreasing: the walk goes one cell past the end along the minor step") {
        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(2, 2), cellCoordinates(1, 0), LAYER_GROUND, visitor);

        CHECK(result == 0);
        const std::vector<Call> expectedCalls = visitsThrough(syntheticPathfindGrid,
                                                              nullptr,
                                                              {cellCoordinates(2, 2),
                                                               cellCoordinates(1, 2),
                                                               cellCoordinates(1, 1),
                                                               cellCoordinates(1, 0),
                                                               cellCoordinates(0, 0)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }

    SECTION("a line of one cell visits it and the cell above it (the zero numerator wraps at once)") {
        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(3, 1), cellCoordinates(3, 1), LAYER_GROUND, visitor);

        CHECK(result == 0);
        const std::vector<Call> expectedCalls =
            visitsThrough(syntheticPathfindGrid, nullptr, {cellCoordinates(3, 1), cellCoordinates(3, 2)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }

    SECTION("a line that starts outside the grid visits nothing and answers 0") {
        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(7, 0), cellCoordinates(9, 0), LAYER_GROUND, visitor);

        CHECK(result == 0);
        REQUIRE(cellAlongLineProcMock.calls.empty());
    }

    SECTION("a line that leaves the grid along its major axis ends at the edge with 0") {
        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(2, 1), cellCoordinates(7, 1), LAYER_GROUND, visitor);

        CHECK(result == 0);
        const std::vector<Call> expectedCalls = visitsThrough(syntheticPathfindGrid,
                                                              nullptr,
                                                              {cellCoordinates(2, 1),
                                                               cellCoordinates(3, 1),
                                                               cellCoordinates(4, 1)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }

    SECTION("a nonzero answer on a major step stops the walk and is returned") {
        cellAlongLineProcMock.results = {0, 0, 5};

        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(0, 0), cellCoordinates(4, 0), LAYER_GROUND, visitor);

        CHECK(result == 5);
        const std::vector<Call> expectedCalls = visitsThrough(syntheticPathfindGrid,
                                                              nullptr,
                                                              {cellCoordinates(0, 0),
                                                               cellCoordinates(1, 0),
                                                               cellCoordinates(2, 0)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }

    SECTION("a nonzero answer on a minor step stops the walk and is returned") {
        cellAlongLineProcMock.results = {0, 9};

        const Int result =
            cellLineWalker.visitCellsAlongLine(cellCoordinates(0, 0), cellCoordinates(4, 2), LAYER_GROUND, visitor);

        CHECK(result == 9);
        const std::vector<Call> expectedCalls =
            visitsThrough(syntheticPathfindGrid, nullptr, {cellCoordinates(0, 0), cellCoordinates(0, 1)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }
}

TEST_CASE("CellLineWalker", "[iterateCellsAlongLine][cellCoordinates]") {
    SyntheticPathfindGrid syntheticPathfindGrid(openGroundRows);
    const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
    Pathfinder* pathfinder = testablePathfinder.get();
    CellLineWalker cellLineWalker(*testablePathfinder);
    CellAlongLineProcMock cellAlongLineProcMock;

    SECTION("the callback gets the pathfinder and each cell of the walk") {
        const Int result = cellLineWalker.iterateCellsAlongLine(cellCoordinates(4, 0),
                                                                cellCoordinates(1, 1),
                                                                LAYER_GROUND,
                                                                CellAlongLineProcMock::visitCellCallback,
                                                                &cellAlongLineProcMock);

        CHECK(result == 0);
        // x major, decreasing: the numerator (1, then +1 a step) reaches 3 at (3, 0), so the minor step to (3, 1).
        const std::vector<Call> expectedCalls = visitsThrough(syntheticPathfindGrid,
                                                              pathfinder,
                                                              {cellCoordinates(4, 0),
                                                               cellCoordinates(3, 0),
                                                               cellCoordinates(3, 1),
                                                               cellCoordinates(2, 1),
                                                               cellCoordinates(1, 1)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }

    SECTION("the callback's nonzero answer is returned") {
        cellAlongLineProcMock.results = {0, 3};

        const Int result = cellLineWalker.iterateCellsAlongLine(cellCoordinates(0, 2),
                                                                cellCoordinates(4, 2),
                                                                LAYER_GROUND,
                                                                CellAlongLineProcMock::visitCellCallback,
                                                                &cellAlongLineProcMock);

        CHECK(result == 3);
        const std::vector<Call> expectedCalls =
            visitsThrough(syntheticPathfindGrid, pathfinder, {cellCoordinates(0, 2), cellCoordinates(1, 2)});
        REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
    }
}

TEST_CASE("CellLineWalker", "[iterateCellsAlongLine][worldCoordinates]") {
    SyntheticPathfindGrid syntheticPathfindGrid(openGroundRows);
    const auto testablePathfinder = std::make_unique<TestablePathfinder>(syntheticPathfindGrid);
    Pathfinder* pathfinder = testablePathfinder.get();
    CellLineWalker cellLineWalker(*testablePathfinder);
    CellAlongLineProcMock cellAlongLineProcMock;

    // The end inside the last cell of the row, or beyond the grid (clamped to that cell).
    const Real endCellX = GENERATE(4.0f, 9.0f);
    const Int result = cellLineWalker.iterateCellsAlongLine(worldPositionInCell(1.0f, 1.0f),
                                                            worldPositionInCell(endCellX, 1.0f),
                                                            LAYER_GROUND,
                                                            CellAlongLineProcMock::visitCellCallback,
                                                            &cellAlongLineProcMock);

    CHECK(result == 0);
    const std::vector<Call> expectedCalls = visitsThrough(syntheticPathfindGrid,
                                                          pathfinder,
                                                          {cellCoordinates(1, 1),
                                                           cellCoordinates(2, 1),
                                                           cellCoordinates(3, 1),
                                                           cellCoordinates(4, 1)});
    REQUIRE(cellAlongLineProcMock.calls == expectedCalls);
}
