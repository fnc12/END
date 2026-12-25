// TestMapFrameCrcReport (Common/TestMapFrameCrcReport.h): -testMapCrcLog and -testMapCrcTrace. print reads the logic's
// objects, players and AI: covered by the headless -testMap scripts (scripts/qa/maps/) until those singletons are
// injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapFrameCrcReport.h"

#include <string>

TEST_CASE("TestMapFrameCrcReport", "[isCrcLogFrame]") {
    SECTION("no range: no frame") {
        const TestMapFrameCrcReport testMapFrameCrcReport("", 0);
        const UnsignedInt frame = GENERATE(0u, 1u, 900u);

        CHECK_FALSE(testMapFrameCrcReport.isCrcLogFrame(frame));
    }
    SECTION("first-last: the frames from first to last") {
        const TestMapFrameCrcReport testMapFrameCrcReport("880-900", 0);

        CHECK_FALSE(testMapFrameCrcReport.isCrcLogFrame(879));
        CHECK(testMapFrameCrcReport.isCrcLogFrame(880));
        CHECK(testMapFrameCrcReport.isCrcLogFrame(890));
        CHECK(testMapFrameCrcReport.isCrcLogFrame(900));
        CHECK_FALSE(testMapFrameCrcReport.isCrcLogFrame(901));
    }
    SECTION("one frame without a dash: that frame") {
        const TestMapFrameCrcReport testMapFrameCrcReport("42", 0);

        CHECK_FALSE(testMapFrameCrcReport.isCrcLogFrame(41));
        CHECK(testMapFrameCrcReport.isCrcLogFrame(42));
        CHECK_FALSE(testMapFrameCrcReport.isCrcLogFrame(43));
    }
}

TEST_CASE("TestMapFrameCrcReport", "[sectionName]") {
    const TestMapFrameCrcReport testMapFrameCrcReport("", 0);
    const auto [section, expectedName] = GENERATE(table<TestMapLogicCrcSection, std::string>({
        {TestMapLogicCrcSection::Objects, "objects"},
        {TestMapLogicCrcSection::Seed, "seed"},
        {TestMapLogicCrcSection::Partition, "partition"},
        {TestMapLogicCrcSection::Players, "players"},
        {TestMapLogicCrcSection::AI, "ai"},
        {TestMapLogicCrcSection::EndTriggers, "end_triggers"},
        {TestMapLogicCrcSection::Count, "-"},
    }));

    CHECK(std::string(testMapFrameCrcReport.sectionName(section)) == expectedName);
}
