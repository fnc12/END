// TestMapAIDifficulties (Common/TestMapAIDifficulties.h): -testMapAIDifficulty, one difficulty or one per AI slot.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapAIDifficulties.h"
#include "Common/TestMapListParser.h"

#include <cstddef>
#include <string_view>

TEST_CASE("TestMapAIDifficulties", "[ofSlot]") {
    const TestMapListParser testMapListParser;

    SECTION("no difficulty: every slot medium") {
        const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
        const std::size_t aiIndex = GENERATE(0u, 1u, 6u);

        CHECK(testMapAIDifficulties.ofSlot(aiIndex) == 1);
    }
    SECTION("one difficulty: every slot's") {
        const TestMapAIDifficulties testMapAIDifficulties("hard", testMapListParser);
        const std::size_t aiIndex = GENERATE(0u, 1u, 6u);

        CHECK(testMapAIDifficulties.ofSlot(aiIndex) == 2);
    }
    SECTION("a list: each slot its own, the slots past its end the last one") {
        const TestMapAIDifficulties testMapAIDifficulties("easy;hard;medium;easy", testMapListParser);
        const auto [aiIndex, expectedDifficulty] = GENERATE(table<std::size_t, Int>({
            {0, 0},
            {1, 2},
            {2, 1},
            {3, 0},
            {4, 0},
            {6, 0},
        }));

        CHECK(testMapAIDifficulties.ofSlot(aiIndex) == expectedDifficulty);
    }
}

TEST_CASE("TestMapAIDifficulties", "[difficultyOf]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const auto [word, expectedDifficulty] = GENERATE(table<std::string_view, Int>({
        {"easy", 0},
        {"Easy", 0},
        {"medium", 1},
        {"hard", 2},
        {"HARD", 2},
        {"brutal", 2},
        {"Brutal", 2},
        {"", 1},
        {"nope", 1},
        {"easy ", 1},
    }));

    CHECK(testMapAIDifficulties.difficultyOf(word) == expectedDifficulty);
}
