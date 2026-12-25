// GameEngine with the test map it is given (its public field testMap: TestMapMock or none). The engine is never
// initialized (TestableGameEngine: null factories), so only what needs no engine global is called: updateTestMap, the test
// map's part of each frame's update() (the rest of update() runs the radar, audio, client and logic).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "TestableGameEngine.h"
#include "TestMapMock.h"

#include <memory>
#include <vector>

TEST_CASE("GameEngine", "[updateTestMap]") {
    TestableGameEngine gameEngine;

    SECTION("a test map: its orders of this frame, once") {
        auto testMapMock = std::make_unique<TestMapMock>();
        TestMapMock& testMapMockReference = *testMapMock;
        gameEngine.testMap = std::move(testMapMock);

        gameEngine.updateTestMap();

        const std::vector<TestMapMock::Call> expectedCalls = {TestMapMock::UpdateOrdersCall{}};
        REQUIRE(testMapMockReference.calls == expectedCalls);
    }
    SECTION("no test map: nothing is called") {
        REQUIRE(gameEngine.testMap == nullptr);

        gameEngine.updateTestMap();

        REQUIRE(gameEngine.testMap == nullptr);
    }
}

TEST_CASE("GameEngine", "[getTestMap]") {
    TestableGameEngine gameEngine;

    SECTION("a test map: the engine's") {
        auto testMapMock = std::make_unique<TestMapMock>();
        const TestMap* testMapPointer = testMapMock.get();
        gameEngine.testMap = std::move(testMapMock);

        REQUIRE(gameEngine.getTestMap() == testMapPointer);
    }
    SECTION("no test map: null") {
        REQUIRE(gameEngine.getTestMap() == nullptr);
    }
}
