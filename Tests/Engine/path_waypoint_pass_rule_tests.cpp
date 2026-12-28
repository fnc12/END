// PathWaypointPassRule (GameLogic/PathWaypointPassRule.h): whether a unit on a waypoint path is past its current
// waypoint. One test case per function, a section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameLogic/PathWaypointPassRule.h"

namespace {
    Coord2D point(Real x, Real y) {
        Coord2D coord;
        coord.x = x;
        coord.y = y;
        return coord;
    }
}  // namespace

TEST_CASE("PathWaypointPassRule", "[hasPassed]") {
    const PathWaypointPassRule pathWaypointPassRule;
    // A corridor's path east: (470, 735) -> (1500, 735) -> (2530, 735), the unit going to the middle one.
    const Coord2D prior = point(470.0f, 735.0f);
    const Coord2D current = point(1500.0f, 735.0f);
    const Coord2D next = point(2530.0f, 735.0f);

    SECTION("not yet at the waypoint (behind it, or level with it): not past") {
        const Real x = GENERATE(480.0f, 1400.0f, 1500.0f);
        CHECK_FALSE(pathWaypointPassRule.hasPassed(point(x, 760.0f), &prior, current, next));
    }
    SECTION("ahead of it towards the next (the replay's wave unit 100 past it after a fight): past") {
        const Real x = GENERATE(1501.0f, 1600.0f, 2600.0f);
        CHECK(pathWaypointPassRule.hasPassed(point(x, 760.0f), &prior, current, next));
    }
    SECTION("the path's first waypoint (no prior): past as soon as ahead of it") {
        CHECK(pathWaypointPassRule.hasPassed(point(1510.0f, 700.0f), nullptr, current, next));
        CHECK_FALSE(pathWaypointPassRule.hasPassed(point(1490.0f, 700.0f), nullptr, current, next));
    }
    SECTION("a hairpin: ahead along the next segment but still nearer the segment that leads to the waypoint: not "
            "past") {
        // (470, 735) -> (1500, 735) -> back west to (500, 835): a unit at (1000, 740) is ahead of the waypoint towards
        // the next one, but still on the way to it; one at (1000, 800) is on the way back.
        const Coord2D hairpinNext = point(500.0f, 835.0f);
        CHECK_FALSE(pathWaypointPassRule.hasPassed(point(1000.0f, 740.0f), &prior, current, hairpinNext));
        CHECK(pathWaypointPassRule.hasPassed(point(1000.0f, 800.0f), &prior, current, hairpinNext));
    }
    SECTION("a waypoint on itself (zero-length segment): the distance is to the point") {
        CHECK(pathWaypointPassRule.hasPassed(point(1600.0f, 735.0f), &current, current, next));
    }
}
