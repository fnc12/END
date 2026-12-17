// END @build fnc12 17/12/2026 The pathfinder's zones (PathfindZoneManager) on small synthetic grids
// (SyntheticPathfindGrid): which cells a locomotor can get between, by the surfaces it moves on.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameLogic/AIPathfind.h"

#include "SyntheticPathfindGrid.h"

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
