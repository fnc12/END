// TestMapRallyPoint (Common/TestMapRallyPoint.h): -testMapRallyPoint "name,x,y,frame" or "name,target,frame". The
// engine's globals stay null
// here: there is no script engine to find the object by, so send and print take the branches of a missing object (a
// set rally point is covered by the headless shipyard script, scripts/qa/maps/).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapRallyPoint.h"
#include "StandardErrorCapture.h"

#include <string>
#include <vector>

TEST_CASE("TestMapRallyPoint", "[isRequested]") {
    SECTION("no setting") {
        CHECK_FALSE(TestMapRallyPoint("").isRequested());
    }
    SECTION("a setting") {
        CHECK(TestMapRallyPoint("Shipyard,10,20,30").isRequested());
    }
}

TEST_CASE("TestMapRallyPoint", "[fields]") {
    SECTION("the parts at the commas") {
        const std::vector<std::string> expectedFields = {"Shipyard", "10", "20.5", "30"};

        CHECK(TestMapRallyPoint("Shipyard,10,20.5,30").fields() == expectedFields);
    }
    SECTION("no setting: one empty part") {
        const std::vector<std::string> expectedFields = {""};

        CHECK(TestMapRallyPoint("").fields() == expectedFields);
    }
}

TEST_CASE("TestMapRallyPoint", "[frame]") {
    SECTION("four parts: the fourth") {
        CHECK(TestMapRallyPoint("Shipyard,10,20,30").frame() == 30u);
    }
    SECTION("three parts (on a building): the third") {
        CHECK(TestMapRallyPoint("Barracks,Bunker,40").frame() == 40u);
    }
    SECTION("neither four nor three parts: 0") {
        CHECK(TestMapRallyPoint("Shipyard,10").frame() == 0u);
        CHECK(TestMapRallyPoint("Shipyard,10,20,30,40").frame() == 0u);
        CHECK(TestMapRallyPoint("").frame() == 0u);
    }
}

TEST_CASE("TestMapRallyPoint", "[send]") {
    StandardErrorCapture standardErrorCapture;

    SECTION("no such object: the error, no message") {
        TestMapRallyPoint("Nobody,10,10,20").send();

        CHECK(standardErrorCapture.text() ==
              "TEST_MAP error: -testMapRallyPoint 'Nobody,10,10,20': no such object (name,x,y,frame or "
              "name,target,frame)\n");
    }
    SECTION("on a building, no such object: the same error") {
        TestMapRallyPoint("Nobody,Bunker,20").send();

        CHECK(standardErrorCapture.text() == "TEST_MAP error: -testMapRallyPoint 'Nobody,Bunker,20': no such object "
                                             "(name,x,y,frame or name,target,frame)\n");
    }
    SECTION("neither four nor three parts: the same error") {
        TestMapRallyPoint("Nobody,10").send();

        CHECK(standardErrorCapture.text() ==
              "TEST_MAP error: -testMapRallyPoint 'Nobody,10': no such object (name,x,y,frame or name,target,frame)\n");
    }
}

TEST_CASE("TestMapRallyPoint", "[print]") {
    StandardErrorCapture standardErrorCapture;

    SECTION("no such object: not set, with the object's name") {
        TestMapRallyPoint("Nobody,10,10,20").print();

        CHECK(standardErrorCapture.text() == "TEST_MAP rally_point object=Nobody set=no\n");
    }
    SECTION("on a building, no such object: not set either") {
        TestMapRallyPoint("Nobody,Bunker,20").print();

        CHECK(standardErrorCapture.text() == "TEST_MAP rally_point object=Nobody set=no\n");
    }
}
