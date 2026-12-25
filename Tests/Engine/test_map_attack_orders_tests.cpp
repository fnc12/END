// TestMapAttackOrders (Common/TestMapAttackOrders.h): -testMapAttack and -testMapAttackGround. The engine's globals stay
// null here: no script engine finds the objects, so the orders of the frame take their missing-object branches (an
// attack sent is covered by the headless shipyard script, scripts/qa/maps/).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapAttackOrders.h"
#include "Common/TestMapListParser.h"
#include "StandardErrorCapture.h"

#include <string>

TEST_CASE("TestMapAttackOrders", "[send]") {
    const TestMapListParser testMapListParser;
    StandardErrorCapture standardErrorCapture;

    SECTION("the orders of this frame: no such object, each named") {
        const TestMapAttackOrders testMapAttackOrders("Tank,Target,50;Tank,Target,50,force;Tank,Target,51",
                                                      "Tank,10,10,50;Tank,10,10,51",
                                                      testMapListParser);

        testMapAttackOrders.send(50);

        CHECK(standardErrorCapture.text() == "TEST_MAP error: -testMapAttack 'Tank,Target': no such object or target\n"
                                             "TEST_MAP error: -testMapAttack 'Tank,Target': no such object or target\n"
                                             "TEST_MAP error: -testMapAttackGround 'Tank': no such object\n");
    }
    SECTION("orders of other frames or of the wrong number of fields: nothing") {
        const TestMapAttackOrders testMapAttackOrders("Tank,Target,51;Tank,50;Tank,Target,50,force,more",
                                                      "Tank,10,51;Tank,10,10,51",
                                                      testMapListParser);

        testMapAttackOrders.send(50);

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapAttackOrders", "[canAttackName]") {
    const TestMapListParser testMapListParser;
    const TestMapAttackOrders testMapAttackOrders("", "", testMapListParser);
    const auto [canAttackResult, expectedName] = GENERATE(table<CanAttackResult, std::string>({
        {ATTACKRESULT_NOT_POSSIBLE, "not_possible"},
        {ATTACKRESULT_INVALID_SHOT, "invalid_shot"},
        {ATTACKRESULT_POSSIBLE_AFTER_MOVING, "possible_after_moving"},
        {ATTACKRESULT_POSSIBLE, "possible"},
        {static_cast<CanAttackResult>(99), "unknown"},
    }));

    CHECK(std::string(testMapAttackOrders.canAttackName(canAttackResult)) == expectedName);
}
