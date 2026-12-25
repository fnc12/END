// TestMapRoadReport (Common/TestMapRoadReport.h): -testMapRoads. The engine's globals stay null here: without a terrain
// visual there are no road counts to print (the counts of a windowed game are covered by its test games).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapRoadReport.h"
#include "StandardErrorCapture.h"

TEST_CASE("TestMapRoadReport", "[print]") {
    TestMapRoadReport testMapRoadReport;
    StandardErrorCapture standardErrorCapture;

    SECTION("no terrain visual: nothing") {
        testMapRoadReport.print(1);

        CHECK(standardErrorCapture.text().empty());
    }
}
