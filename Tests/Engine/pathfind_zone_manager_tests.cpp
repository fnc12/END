// The pathfinder's zones (PathfindZoneManager) on small synthetic grids
// (SyntheticPathfindGrid): which cells a locomotor can get between, by the surfaces it moves on, and the frame they
// are calculated next as a save keeps it.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameLogic/AIPathfind.h"

#include "SyntheticPathfindGrid.h"
#include "TemporaryFile.h"

#include <string>
#include <vector>

namespace {
    const std::vector<std::string> riverRows{
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
        "....~~~~....",
    };

    void saveCalculationFrame(PathfindZoneManager& zoneManager, const TemporaryFile& saveFile) {
        XferSave xferSave;
        xferSave.open(saveFile.path().c_str());
        zoneManager.xferCalculationFrame(xferSave);
        xferSave.close();
    }

    void loadCalculationFrame(PathfindZoneManager& zoneManager, const TemporaryFile& saveFile) {
        XferLoad xferLoad;
        xferLoad.open(saveFile.path().c_str());
        zoneManager.xferCalculationFrame(xferLoad);
        xferLoad.close();
    }
}

TEST_CASE("Open ground is one zone for a ground locomotor", "[engine][pathfinder][zones]") {
    // Wider and higher than a zone block (10 cells), so the blocks' zones are joined too.
    SyntheticPathfindGrid grid(std::vector<std::string>(25, std::string(25, '.')));
    PathfindZoneManager zoneManager;
    zoneManager.allocateBlocks(grid.bounds());
    zoneManager.calculateZones(grid.map(), grid.layers(), grid.bounds());

    const zoneStorageType cornerZone =
        zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, grid.cellAt(0, 0).getZone());
    CHECK(cornerZone != PathfindZoneManager::UNINITIALIZED_ZONE);
    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, grid.cellAt(24, 24).getZone()) == cornerZone);
    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, grid.cellAt(12, 3).getZone()) == cornerZone);
}

TEST_CASE("A river parts the banks for a ground locomotor, not for an amphibious one", "[engine][pathfinder][zones]") {
    SyntheticPathfindGrid grid(riverRows);
    PathfindZoneManager zoneManager;
    zoneManager.allocateBlocks(grid.bounds());
    zoneManager.calculateZones(grid.map(), grid.layers(), grid.bounds());

    const PathfindCell& westBank = grid.cellAt(0, 5);
    const PathfindCell& eastBank = grid.cellAt(11, 5);
    const PathfindCell& river = grid.cellAt(5, 5);

    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, westBank.getZone()) !=
          zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, eastBank.getZone()));

    const LocomotorSurfaceTypeMask amphibious = LOCOMOTORSURFACE_GROUND | LOCOMOTORSURFACE_WATER;
    CHECK(zoneManager.getEffectiveZone(amphibious, false, westBank.getZone()) ==
          zoneManager.getEffectiveZone(amphibious, false, eastBank.getZone()));
    CHECK(zoneManager.getEffectiveZone(amphibious, false, westBank.getZone()) ==
          zoneManager.getEffectiveZone(amphibious, false, river.getZone()));

    // A boat: the river is its own zone, apart from either bank.
    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_WATER, false, river.getZone()) !=
          zoneManager.getEffectiveZone(LOCOMOTORSURFACE_WATER, false, westBank.getZone()));
}

TEST_CASE("A cliff ridge parts the ground for wheels, not for a cliff climber", "[engine][pathfinder][zones]") {
    SyntheticPathfindGrid grid({
        "....^^....",
        "....^^....",
        "....^^....",
        "....^^....",
        "....^^....",
        "....^^....",
    });
    PathfindZoneManager zoneManager;
    zoneManager.allocateBlocks(grid.bounds());
    zoneManager.calculateZones(grid.map(), grid.layers(), grid.bounds());

    const PathfindCell& westSide = grid.cellAt(0, 0);
    const PathfindCell& eastSide = grid.cellAt(9, 5);

    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, westSide.getZone()) !=
          zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, eastSide.getZone()));

    const LocomotorSurfaceTypeMask climber = LOCOMOTORSURFACE_GROUND | LOCOMOTORSURFACE_CLIFF;
    CHECK(zoneManager.getEffectiveZone(climber, false, westSide.getZone()) ==
          zoneManager.getEffectiveZone(climber, false, eastSide.getZone()));
}

TEST_CASE("Ground walled in by impassable cells is a zone of its own", "[engine][pathfinder][zones]") {
    SyntheticPathfindGrid grid({
        "............",
        "..#######...",
        "..#.....#...",
        "..#.....#...",
        "..#######...",
        "............",
    });
    PathfindZoneManager zoneManager;
    zoneManager.allocateBlocks(grid.bounds());
    zoneManager.calculateZones(grid.map(), grid.layers(), grid.bounds());

    const PathfindCell& outside = grid.cellAt(0, 0);
    const PathfindCell& outsideFarCorner = grid.cellAt(11, 5);
    const PathfindCell& walledIn = grid.cellAt(5, 2);

    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, outside.getZone()) ==
          zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, outsideFarCorner.getZone()));
    CHECK(zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, outside.getZone()) !=
          zoneManager.getEffectiveZone(LOCOMOTORSURFACE_GROUND, false, walledIn.getZone()));
}

TEST_CASE("PathfindZoneManager", "[xferCalculationFrame]") {
    const TemporaryFile saveFile("pathfind_zone_manager_calculation_frame.sav");
    // A new zone manager calculates at once (frame 0).
    PathfindZoneManager saved;
    saveCalculationFrame(saved, saveFile);

    SyntheticPathfindGrid grid(std::vector<std::string>(4, std::string(4, '.')));
    PathfindZoneManager loaded;
    loaded.allocateBlocks(grid.bounds());
    loaded.calculateZones(grid.map(), grid.layers(), grid.bounds());

    SECTION("the load keeps the frame it has until restoreCalculationFrameFromSave") {
        loadCalculationFrame(loaded, saveFile);
        CHECK(loaded.getNextCalculationFrame() == 0xffffffff);
    }
    SECTION("a save keeps the frame the zones are calculated next") {
        saveCalculationFrame(loaded, saveFile);
        PathfindZoneManager other;
        loadCalculationFrame(other, saveFile);
        other.restoreCalculationFrameFromSave();
        CHECK(other.getNextCalculationFrame() == 0xffffffff);
    }
}

TEST_CASE("PathfindZoneManager", "[restoreCalculationFrameFromSave]") {
    const TemporaryFile saveFile("pathfind_zone_manager_restore.sav");
    PathfindZoneManager saved;
    saveCalculationFrame(saved, saveFile);
    SyntheticPathfindGrid grid(std::vector<std::string>(4, std::string(4, '.')));
    PathfindZoneManager loaded;
    loaded.allocateBlocks(grid.bounds());
    loaded.calculateZones(grid.map(), grid.layers(), grid.bounds());

    SECTION("after a load: the saved frame") {
        loadCalculationFrame(loaded, saveFile);
        loaded.restoreCalculationFrameFromSave();
        CHECK(loaded.getNextCalculationFrame() == 0);
    }
    SECTION("only once: a later calculation stands") {
        loadCalculationFrame(loaded, saveFile);
        loaded.restoreCalculationFrameFromSave();
        loaded.calculateZones(grid.map(), grid.layers(), grid.bounds());
        loaded.restoreCalculationFrameFromSave();
        CHECK(loaded.getNextCalculationFrame() == 0xffffffff);
    }
    SECTION("without a load (an older save): the frame stays") {
        loaded.restoreCalculationFrameFromSave();
        CHECK(loaded.getNextCalculationFrame() == 0xffffffff);
    }
    SECTION("reset forgets the loaded frame (a new map)") {
        loadCalculationFrame(loaded, saveFile);
        loaded.reset();
        loaded.restoreCalculationFrameFromSave();
        CHECK(loaded.getNextCalculationFrame() == 0xffffffff);
    }
}

TEST_CASE("PathfindZoneManager", "[getNextCalculationFrame]") {
    PathfindZoneManager zoneManager;
    SECTION("a new zone manager: at once") {
        CHECK(zoneManager.getNextCalculationFrame() == 0);
    }
    SECTION("after a calculation: none planned") {
        SyntheticPathfindGrid grid(std::vector<std::string>(4, std::string(4, '.')));
        zoneManager.allocateBlocks(grid.bounds());
        zoneManager.calculateZones(grid.map(), grid.layers(), grid.bounds());
        CHECK(zoneManager.getNextCalculationFrame() == 0xffffffff);
    }
}
