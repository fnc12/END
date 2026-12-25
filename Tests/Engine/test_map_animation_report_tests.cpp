// TestMapAnimationReport (Common/TestMapAnimationReport.h): -testMapAnimations. The engine's globals stay null here:
// without a display no animation is found (one found is covered by the headless map-animations script,
// scripts/qa/maps/). printObject needs an object with a drawable: covered by the same scripts.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapAnimationReport.h"
#include "Common/TestMapListParser.h"
#include "StandardErrorCapture.h"

TEST_CASE("TestMapAnimationReport", "[print]") {
    const TestMapListParser testMapListParser;
    const TestMapAnimationReport testMapAnimationReport(testMapListParser);
    StandardErrorCapture standardErrorCapture;

    SECTION("each animation: not found without a display") {
        testMapAnimationReport.print("AVCrusader_SKN.AVCrusader_MTA;Missing.Clip");

        CHECK(standardErrorCapture.text() ==
              "TEST_MAP animation name=AVCrusader_SKN.AVCrusader_MTA found=no frames=-1\n"
              "TEST_MAP animation name=Missing.Clip found=no frames=-1\n");
    }
    SECTION("no animations: nothing") {
        testMapAnimationReport.print("");

        CHECK(standardErrorCapture.text().empty());
    }
}
