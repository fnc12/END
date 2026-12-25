// TestMapBuildOrders (Common/TestMapBuildOrders.h): -testMapBuild. The engine's globals stay null here: no script engine
// and no control bar find the producer and its button, so the orders of the frame take their error branches (units,
// structures and upgrades ordered are covered by the headless shipyard script, scripts/qa/maps/).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapBuildOrders.h"
#include "Common/TestMapCanMakeName.h"
#include "Common/TestMapListParser.h"
#include "StandardErrorCapture.h"

TEST_CASE("TestMapBuildOrders", "[send]") {
    const TestMapListParser testMapListParser;
    const TestMapCanMakeName testMapCanMakeName;
    StandardErrorCapture standardErrorCapture;

    SECTION("a unit's order of this frame: no such producer or button") {
        const TestMapBuildOrders testMapBuildOrders("Factory,Command_Build,30", testMapListParser, testMapCanMakeName);

        testMapBuildOrders.send(30);

        CHECK(standardErrorCapture.text() ==
              "TEST_MAP error: -testMapBuild 'Factory,Command_Build': no such producer or build button\n");
    }
    SECTION("a structure's order of this frame: no such dozer or construct button") {
        const TestMapBuildOrders testMapBuildOrders("Dozer,Command_Construct,30,100,200",
                                                    testMapListParser,
                                                    testMapCanMakeName);

        testMapBuildOrders.send(30);

        CHECK(standardErrorCapture.text() ==
              "TEST_MAP error: -testMapBuild: no such dozer or construct button at frame 30\n");
    }
    SECTION("orders of other frames or of the wrong number of fields: nothing") {
        const TestMapBuildOrders testMapBuildOrders("Factory,Command_Build,31;Factory,30;Dozer,Command,30,100",
                                                    testMapListParser,
                                                    testMapCanMakeName);

        testMapBuildOrders.send(30);

        CHECK(standardErrorCapture.text().empty());
    }
}
