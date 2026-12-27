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

// The cells units hold in the pathfinder (a unit's goal, a unit standing there, an aircraft's goal) as a save keeps
// them (Pathfinder::xfer version 3) and a load puts them back (Pathfinder::loadPostProcess), on a synthetic grid with a
// real Pathfinder (TestablePathfinder). Without them a load marked the cells anew from the units, not as the saved
// game had them, and the units went another way after the load. The zone of each cell too (Pathfinder::xfer
// version 4).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/Pathfinder/PathfindUnitCell.h"

#include "PathfinderXfer.h"
#include "SyntheticPathfindGrid.h"
#include "TemporaryFile.h"
#include "TestablePathfinder.h"

#include <string>
#include <vector>

namespace {
    const std::vector<std::string> openGroundRows(6, std::string(6, '.'));

    PathfindUnitCell
    unitCell(Int cellX, Int cellY, UnsignedInt goalUnit, UnsignedInt positionUnit, UnsignedInt aircraft) {
        PathfindUnitCell result;
        result.cellX = cellX;
        result.cellY = cellY;
        result.goalUnitID = static_cast<ObjectID>(goalUnit);
        result.positionUnitID = static_cast<ObjectID>(positionUnit);
        result.goalAircraftID = static_cast<ObjectID>(aircraft);
        return result;
    }

    // A unit standing at its goal, a unit moving (its position here, its goal next to it), a unit standing where
    // another one has its goal, and an aircraft's goal.
    const std::vector<PathfindUnitCell> savedUnitCells{
        unitCell(1, 1, 10, 10, 0),
        unitCell(2, 1, 0, 11, 0),
        unitCell(3, 1, 11, 0, 0),
        unitCell(4, 4, 12, 13, 0),
        unitCell(5, 5, 0, 0, 14),
    };
}

TEST_CASE("PathfindUnitCell", "[xfer]") {
    PathfindUnitCell saved = unitCell(7, 9, 21, 22, 23);
    saved.layer = LAYER_WALL;
    const TemporaryFile saveFile("pathfind_unit_cell.sav");
    {
        XferSave xferSave;
        xferSave.open(saveFile.path().c_str());
        saved.xfer(xferSave);
        xferSave.close();
    }
    PathfindUnitCell loaded;
    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    loaded.xfer(xferLoad);
    xferLoad.close();
    CHECK(loaded == saved);
}

TEST_CASE("Pathfinder", "[xfer]") {
    SyntheticPathfindGrid grid(openGroundRows);
    TestablePathfinder pathfinder(grid);
    for (const PathfindUnitCell& saved: savedUnitCells) {
        grid.markUnitCell(saved);
    }
    const TemporaryFile saveFile("pathfinder_unit_cells.sav");

    SECTION("version 3: the load holds every cell a unit holds until loadPostProcess puts them back") {
        PathfinderXfer(pathfinder).save(saveFile);
        grid.clearUnitCells();
        grid.markUnitCell(unitCell(0, 0, 99, 0, 0));

        PathfinderXfer(pathfinder).load(saveFile);
        CHECK(pathfinder.areUnitCellsFromSave());
        CHECK(grid.unitCells() == std::vector<PathfindUnitCell>{unitCell(0, 0, 99, 0, 0)});
        pathfinder.loadPostProcess();
        CHECK(grid.unitCells() == savedUnitCells);
    }
    SECTION("version 2: the save holds no cells, the units' AI marks them") {
        PathfinderXfer(pathfinder).saveVersion2(saveFile);
        PathfinderXfer(pathfinder).load(saveFile);
        CHECK_FALSE(pathfinder.areUnitCellsFromSave());
    }
    SECTION("version 4: each cell's zone as the save had it, not as the load calculated it") {
        const IRegion2D& bounds = grid.bounds();
        for (Int cellX = bounds.lo.x; cellX <= bounds.hi.x; ++cellX) {
            for (Int cellY = bounds.lo.y; cellY <= bounds.hi.y; ++cellY) {
                grid.map()[cellX][cellY].setZone(static_cast<zoneStorageType>(7 + cellX * 10 + cellY));
            }
        }
        PathfinderXfer(pathfinder).save(saveFile);
        for (Int cellX = bounds.lo.x; cellX <= bounds.hi.x; ++cellX) {
            for (Int cellY = bounds.lo.y; cellY <= bounds.hi.y; ++cellY) {
                grid.map()[cellX][cellY].setZone(1);
            }
        }

        PathfinderXfer(pathfinder).load(saveFile);
        for (Int cellX = bounds.lo.x; cellX <= bounds.hi.x; ++cellX) {
            for (Int cellY = bounds.lo.y; cellY <= bounds.hi.y; ++cellY) {
                CHECK(grid.cellAt(cellX, cellY).getZone() == static_cast<zoneStorageType>(7 + cellX * 10 + cellY));
            }
        }
    }
    grid.clearUnitCells();
}

TEST_CASE("Pathfinder", "[loadPostProcess]") {
    SyntheticPathfindGrid grid(openGroundRows);
    TestablePathfinder pathfinder(grid);
    for (const PathfindUnitCell& saved: savedUnitCells) {
        grid.markUnitCell(saved);
    }
    const TemporaryFile saveFile("pathfinder_load_post_process.sav");

    SECTION("with the saved cells: every unit leaves the cells the load marked, the saved marks come back") {
        PathfinderXfer(pathfinder).save(saveFile);
        grid.clearUnitCells();
        // What a load marks from the units (AIUpdateInterface): a moving unit's goal at its position, the cell
        // another unit has its goal in taken by a third.
        grid.markUnitCell(unitCell(2, 1, 11, 11, 0));
        grid.markUnitCell(unitCell(4, 4, 15, 0, 0));
        PathfinderXfer(pathfinder).load(saveFile);

        pathfinder.loadPostProcess();
        CHECK(grid.unitCells() == savedUnitCells);
        CHECK(grid.cellAt(1, 1).getFlags() == PathfindCell::UNIT_PRESENT_FIXED);
        CHECK(grid.cellAt(2, 1).getFlags() == PathfindCell::UNIT_PRESENT_MOVING);
        CHECK(grid.cellAt(3, 1).getFlags() == PathfindCell::UNIT_GOAL);
        CHECK(grid.cellAt(4, 4).getFlags() == PathfindCell::UNIT_GOAL_OTHER_MOVING);
        CHECK(grid.cellAt(5, 5).getFlags() == PathfindCell::NO_UNITS);
        CHECK(grid.cellAt(5, 5).getGoalAircraft() == static_cast<ObjectID>(14));
        CHECK(grid.cellAt(0, 0).hasInfo() == false);
        CHECK_FALSE(pathfinder.areUnitCellsFromSave());
    }
    SECTION("without them (an older save): the cells stay as the units marked them") {
        PathfinderXfer(pathfinder).saveVersion2(saveFile);
        PathfinderXfer(pathfinder).load(saveFile);

        pathfinder.loadPostProcess();
        CHECK(grid.unitCells() == savedUnitCells);
        CHECK_FALSE(pathfinder.areUnitCellsFromSave());
    }
    grid.clearUnitCells();
}

TEST_CASE("Pathfinder", "[areUnitCellsFromSave]") {
    SyntheticPathfindGrid grid(openGroundRows);
    TestablePathfinder pathfinder(grid);
    const TemporaryFile saveFile("pathfinder_unit_cells_from_save.sav");

    SECTION("a new pathfinder: no") {
        CHECK_FALSE(pathfinder.areUnitCellsFromSave());
    }
    SECTION("from a load of version 3 until loadPostProcess") {
        PathfinderXfer(pathfinder).save(saveFile);
        PathfinderXfer(pathfinder).load(saveFile);
        CHECK(pathfinder.areUnitCellsFromSave());
        pathfinder.loadPostProcess();
        CHECK_FALSE(pathfinder.areUnitCellsFromSave());
    }
}
