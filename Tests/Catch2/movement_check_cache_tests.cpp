// GeneralsX @performance fnc12 14/12/2026 The pathfinder's answers of checkForMovement within one search
// (Core/GameEngine/Include/GameLogic/Pathfinder/MovementCheckCache.h). A stale or mixed up answer would change paths and
// desync games, so an answer must only come back for exactly the same question in the same search.
#include <catch2/catch_all.hpp>

#include "Common/GameType.h"
#include "GameLogic/Pathfinder/MovementCheckCache.h"
#include "GameLogic/Pathfinder/TCheckMovementInfo.h"

namespace {
    constexpr ObjectID battleshipID = static_cast<ObjectID>(17);

    constexpr ObjectID gunboatID = static_cast<ObjectID>(18);

    constexpr ObjectID shipyardID = static_cast<ObjectID>(40);

    IRegion2D makeExtent(Int highX, Int highY) {
        IRegion2D extent;
        extent.lo.x = 0;
        extent.lo.y = 0;
        extent.hi.x = highX;
        extent.hi.y = highY;
        return extent;
    }

    TCheckMovementInfo makeQuestion(Int cellX, Int cellY) {
        TCheckMovementInfo movementInfo = {};
        movementInfo.cell.x = cellX;
        movementInfo.cell.y = cellY;
        movementInfo.layer = LAYER_GROUND;
        movementInfo.radius = 3;
        movementInfo.centerInCell = true;
        movementInfo.considerTransient = false;
        movementInfo.acceptableSurfaces = 2;
        return movementInfo;
    }

    TCheckMovementInfo makeAnswer(Int cellX, Int cellY) {
        TCheckMovementInfo movementInfo = makeQuestion(cellX, cellY);
        movementInfo.allyFixedCount = 2;
        movementInfo.enemyFixed = true;
        movementInfo.allyMoving = true;
        movementInfo.allyGoal = false;
        return movementInfo;
    }

    Bool isAnswered(const MovementCheckCache& movementCheckCache,
                    ObjectID objectID,
                    ObjectID ignoredObstacleID,
                    TCheckMovementInfo movementInfo) {
        Bool canMove = false;
        return movementCheckCache.lookUp(objectID, ignoredObstacleID, movementInfo, canMove);
    }
}

TEST_CASE("A repeated question in the same search gets the first answer", "[pathfinder][movement_check_cache]") {
    MovementCheckCache movementCheckCache;
    movementCheckCache.beginSearch(makeExtent(99, 49));
    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), false);

    TCheckMovementInfo movementInfo = makeQuestion(10, 20);
    movementInfo.allyFixedCount = 99;
    Bool canMove = true;
    REQUIRE(movementCheckCache.lookUp(battleshipID, INVALID_ID, movementInfo, canMove));
    CHECK_FALSE(canMove);
    CHECK(movementInfo.allyFixedCount == 2);
    CHECK(movementInfo.enemyFixed);
    CHECK(movementInfo.allyMoving);
    CHECK_FALSE(movementInfo.allyGoal);
}

TEST_CASE("A question that differs in anything is not answered", "[pathfinder][movement_check_cache]") {
    MovementCheckCache movementCheckCache;
    movementCheckCache.beginSearch(makeExtent(99, 49));
    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), true);

    CHECK(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 20)));
    CHECK_FALSE(isAnswered(movementCheckCache, gunboatID, INVALID_ID, makeQuestion(10, 20)));
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, shipyardID, makeQuestion(10, 20)));
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(11, 20)));
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 21)));

    TCheckMovementInfo otherLayer = makeQuestion(10, 20);
    otherLayer.layer = static_cast<PathfindLayerEnum>(LAYER_GROUND + 1);
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, otherLayer));

    TCheckMovementInfo otherRadius = makeQuestion(10, 20);
    otherRadius.radius = 2;
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, otherRadius));

    TCheckMovementInfo otherCenter = makeQuestion(10, 20);
    otherCenter.centerInCell = false;
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, otherCenter));

    TCheckMovementInfo transient = makeQuestion(10, 20);
    transient.considerTransient = true;
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, transient));

    TCheckMovementInfo otherSurfaces = makeQuestion(10, 20);
    otherSurfaces.acceptableSurfaces = 1;
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, otherSurfaces));
}

TEST_CASE("An answer never outlives its search", "[pathfinder][movement_check_cache]") {
    MovementCheckCache movementCheckCache;
    const IRegion2D extent = makeExtent(99, 49);
    movementCheckCache.beginSearch(extent);
    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), true);
    movementCheckCache.endSearch();
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 20)));

    movementCheckCache.beginSearch(extent);
    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), true);
    movementCheckCache.beginSearch(extent);
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 20)));

    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), true);
    movementCheckCache.beginSearch(makeExtent(199, 49));
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 20)));

    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), true);
    movementCheckCache.reset();
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 20)));
}

TEST_CASE("Every cell keeps its own answer, cells off the map none", "[pathfinder][movement_check_cache]") {
    MovementCheckCache movementCheckCache;
    movementCheckCache.beginSearch(makeExtent(99, 49));
    for (Int cellX = 0; cellX <= 99; ++cellX) {
        for (Int cellY = 0; cellY <= 49; ++cellY) {
            movementCheckCache.remember(battleshipID, INVALID_ID, makeQuestion(cellX, cellY), (cellX + cellY) % 3 == 0);
        }
    }
    for (Int cellX = 0; cellX <= 99; ++cellX) {
        for (Int cellY = 0; cellY <= 49; ++cellY) {
            TCheckMovementInfo movementInfo = makeQuestion(cellX, cellY);
            Bool canMove = false;
            REQUIRE(movementCheckCache.lookUp(battleshipID, INVALID_ID, movementInfo, canMove));
            CHECK(canMove == ((cellX + cellY) % 3 == 0));
        }
    }

    movementCheckCache.remember(battleshipID, INVALID_ID, makeQuestion(-1, 10), true);
    movementCheckCache.remember(battleshipID, INVALID_ID, makeQuestion(100, 10), true);
    movementCheckCache.remember(battleshipID, INVALID_ID, makeQuestion(10, 50), true);
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(-1, 10)));
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(100, 10)));
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 50)));
}

TEST_CASE("Nothing is answered before the first search", "[pathfinder][movement_check_cache]") {
    MovementCheckCache movementCheckCache;
    movementCheckCache.remember(battleshipID, INVALID_ID, makeAnswer(10, 20), true);
    CHECK_FALSE(isAnswered(movementCheckCache, battleshipID, INVALID_ID, makeQuestion(10, 20)));
}
