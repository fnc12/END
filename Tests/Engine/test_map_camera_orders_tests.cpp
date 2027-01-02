// TestMapCameraOrders (Common/TestMapCameraOrders.h): -testMapLookAt and -testMapCameraAt. The engine's globals stay
// null here: no tactical view and no script engine, so the moves of the frame take their error branches (a camera
// moved is covered by windowed test games).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapCameraOrders.h"
#include "Common/TestMapListParser.h"
#include "StandardErrorCapture.h"

TEST_CASE("TestMapCameraOrders", "[lookAtObjects]") {
    const TestMapListParser testMapListParser;
    StandardErrorCapture standardErrorCapture;

    SECTION("the moves of this frame: no such object, each named") {
        const TestMapCameraOrders testMapCameraOrders("Tank,20;Ship,20,1,2,3;Other,21", "", testMapListParser);

        testMapCameraOrders.lookAtObjects(20);

        CHECK(standardErrorCapture.text() == "TEST_MAP error: -testMapLookAt 'Tank': no such object\n"
                                             "TEST_MAP error: -testMapLookAt 'Ship': no such object\n");
    }
    SECTION("moves of other frames or of the wrong number of fields: nothing") {
        const TestMapCameraOrders testMapCameraOrders("Tank,21;Tank,20,1;Tank,20,1,2", "", testMapListParser);

        testMapCameraOrders.lookAtObjects(20);

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapCameraOrders", "[moveCamera]") {
    const TestMapListParser testMapListParser;
    StandardErrorCapture standardErrorCapture;

    SECTION("the moves of this frame: no tactical view") {
        const TestMapCameraOrders testMapCameraOrders("",
                                                      "100,100,25;200,200,25,2;150,150,25,2,45;300,300,26",
                                                      testMapListParser);

        testMapCameraOrders.moveCamera(25);

        CHECK(standardErrorCapture.text() == "TEST_MAP error: -testMapCameraAt: no tactical view\n"
                                             "TEST_MAP error: -testMapCameraAt: no tactical view\n"
                                             "TEST_MAP error: -testMapCameraAt: no tactical view\n");
    }
    SECTION("moves of other frames or of the wrong number of fields: nothing") {
        const TestMapCameraOrders testMapCameraOrders("", "100,100,26;100,25;1,2,25,3,4,5", testMapListParser);

        testMapCameraOrders.moveCamera(25);

        CHECK(standardErrorCapture.text().empty());
    }
}
