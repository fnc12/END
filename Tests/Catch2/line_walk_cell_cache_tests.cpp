// GeneralsX @performance fnc12 14/12/2026 What a path search's line walks know about the cells
// (Core/GameEngine/Include/GameLogic/Pathfinder/LineWalkCellCache.h). A verdict or cost from another search or another
// object would change paths and desync games, so each must only come back in the search and for the key that wrote it.
#include <catch2/catch_all.hpp>

#include "Common/GameType.h"
#include "GameLogic/Pathfinder/LineWalkCellCache.h"

namespace {
    IRegion2D makeExtent(Int highX, Int highY) {
        IRegion2D extent;
        extent.lo.x = 0;
        extent.lo.y = 0;
        extent.hi.x = highX;
        extent.hi.y = highY;
        return extent;
    }

    LineWalkCellKey makeKey(ObjectID objectID) {
        LineWalkCellKey key;
        key.objectID = objectID;
        key.acceptableSurfaces = 2;
        key.radius = 1;
        key.centerInCell = true;
        return key;
    }

    /// The cost the walk would read for this cell, or -1 if it does not know it.
    Int knownCost(const LineWalkCellCache& cache, Int cellX, Int cellY) {
        const UnsignedInt known = cache.getKnownCosts()[cellX * cache.getColumnHeight() + cellY];
        if ((known >> 16) != cache.getCostTag()) {
            return -1;
        }
        return static_cast<Int>(known & 0xFFFFu);
    }
}

TEST_CASE("A verdict comes back in the same search for the same key", "[pathfinder][line-walk]") {
    LineWalkCellCache cache;
    cache.beginSearch(makeExtent(9, 9));
    cache.useKey(makeKey(static_cast<ObjectID>(5)));
    Bool mayEnter = true;
    REQUIRE_FALSE(cache.lookUp(3, 4, mayEnter));
    cache.remember(3, 4, false);
    cache.remember(4, 4, true);
    REQUIRE(cache.lookUp(3, 4, mayEnter));
    REQUIRE_FALSE(mayEnter);
    REQUIRE(cache.lookUp(4, 4, mayEnter));
    REQUIRE(mayEnter);
    REQUIRE_FALSE(cache.lookUp(5, 4, mayEnter));
}

TEST_CASE("Another key or another search forgets the verdicts and costs", "[pathfinder][line-walk]") {
    LineWalkCellCache cache;
    cache.beginSearch(makeExtent(9, 9));
    cache.useKey(makeKey(static_cast<ObjectID>(5)));
    cache.remember(2, 2, true);
    cache.rememberCost(2, 2, 120);
    Bool mayEnter = false;

    cache.useKey(makeKey(static_cast<ObjectID>(5)));  // the same key: nothing forgotten
    REQUIRE(cache.lookUp(2, 2, mayEnter));
    REQUIRE(knownCost(cache, 2, 2) == 120);

    cache.useKey(makeKey(static_cast<ObjectID>(6)));
    REQUIRE_FALSE(cache.lookUp(2, 2, mayEnter));
    REQUIRE(knownCost(cache, 2, 2) == -1);

    cache.remember(2, 2, true);
    cache.rememberCost(2, 2, 80);
    cache.endSearch();
    cache.beginSearch(makeExtent(9, 9));
    cache.useKey(makeKey(static_cast<ObjectID>(6)));
    REQUIRE_FALSE(cache.lookUp(2, 2, mayEnter));
    REQUIRE(knownCost(cache, 2, 2) == -1);
}

TEST_CASE("A cost is kept only for a cell the walk may enter", "[pathfinder][line-walk]") {
    LineWalkCellCache cache;
    cache.beginSearch(makeExtent(9, 9));
    cache.useKey(makeKey(static_cast<ObjectID>(5)));
    cache.rememberCost(1, 1, 40);  // no verdict yet
    REQUIRE(knownCost(cache, 1, 1) == -1);
    cache.remember(1, 1, false);
    cache.rememberCost(1, 1, 40);
    REQUIRE(knownCost(cache, 1, 1) == -1);
    cache.remember(1, 2, true);
    cache.rememberCost(1, 2, 40);
    REQUIRE(knownCost(cache, 1, 2) == 40);
    cache.rememberCost(1, 2, 35);  // the walk lowered it
    REQUIRE(knownCost(cache, 1, 2) == 35);
    cache.rememberCost(1, 2, 65535);
    REQUIRE(knownCost(cache, 1, 2) == 65535);
}

TEST_CASE("Cells off the extent are never known", "[pathfinder][line-walk]") {
    LineWalkCellCache cache;
    cache.beginSearch(makeExtent(4, 4));
    cache.useKey(makeKey(static_cast<ObjectID>(5)));
    cache.remember(-1, 0, true);
    cache.remember(5, 0, true);
    Bool mayEnter = false;
    REQUIRE_FALSE(cache.lookUp(-1, 0, mayEnter));
    REQUIRE_FALSE(cache.lookUp(5, 0, mayEnter));
    REQUIRE_FALSE(cache.lookUp(0, 5, mayEnter));
}

TEST_CASE("Old costs never come back when the cost tag goes round", "[pathfinder][line-walk]") {
    LineWalkCellCache cache;
    cache.beginSearch(makeExtent(3, 3));
    cache.useKey(makeKey(static_cast<ObjectID>(5)));
    cache.remember(0, 0, true);
    cache.rememberCost(0, 0, 7);
    const UnsignedInt firstTag = cache.getCostTag();
    // 65536 searches later the 16 bit tag would be the same again.
    for (int search = 0; search < 65536; ++search) {
        cache.endSearch();
        cache.beginSearch(makeExtent(3, 3));
        REQUIRE(cache.getCostTag() != 0);
    }
    cache.useKey(makeKey(static_cast<ObjectID>(5)));
    REQUIRE(knownCost(cache, 0, 0) == -1);
    (void)firstTag;
}
