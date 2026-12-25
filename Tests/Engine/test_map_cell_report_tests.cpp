// TestMapCellReport (Common/TestMapCellReport.h): -testMapCells. The engine's globals stay null here: without a
// pathfinder each point's line says type=none (a cell of a loaded map is covered by the headless -testMap scripts).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapCellReport.h"
#include "StandardErrorCapture.h"

#include <optional>
#include <string>

TEST_CASE("TestMapCellReport", "[print]") {
    const TestMapCellReport testMapCellReport;
    StandardErrorCapture standardErrorCapture;

    SECTION("each point in order, a malformed one named, empty ones skipped") {
        testMapCellReport.print("100,100;;bad;3,4x;1200.5,7");

        CHECK(standardErrorCapture.text() == "TEST_MAP cell x=100.0 y=100.0 type=none\n"
                                             "TEST_MAP error: -testMapCells point 'bad' is not x,y\n"
                                             "TEST_MAP error: -testMapCells point '3,4x' is not x,y\n"
                                             "TEST_MAP cell x=1200.5 y=7.0 type=none\n");
    }
    SECTION("no points: nothing") {
        testMapCellReport.print("");

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapCellReport", "[parsePoint]") {
    const TestMapCellReport testMapCellReport;

    SECTION("two numbers joined by a comma") {
        const std::optional<Coord2D> point = testMapCellReport.parsePoint("12.5,-3");

        REQUIRE(point.has_value());
        CHECK(point->x == 12.5f);
        CHECK(point->y == -3.0f);
    }
    SECTION("anything else: nothing") {
        const std::string text = GENERATE("", "12", "12;3", ",3", "12,", "12,3,4", "12,3x", "x,3");

        CHECK_FALSE(testMapCellReport.parsePoint(text).has_value());
    }
}

TEST_CASE("TestMapCellReport", "[cellTypeName]") {
    const TestMapCellReport testMapCellReport;
    const auto [cellType, expectedName] = GENERATE(table<PathfindCell::CellType, std::string>({
        {PathfindCell::CELL_CLEAR, "clear"},
        {PathfindCell::CELL_WATER, "water"},
        {PathfindCell::CELL_CLIFF, "cliff"},
        {PathfindCell::CELL_RUBBLE, "rubble"},
        {PathfindCell::CELL_OBSTACLE, "obstacle"},
        {PathfindCell::CELL_BRIDGE_IMPASSABLE, "bridge_impassable"},
        {PathfindCell::CELL_IMPASSABLE, "impassable"},
        {static_cast<PathfindCell::CellType>(0x0f), "unknown"},
    }));

    CHECK(std::string(testMapCellReport.cellTypeName(cellType)) == expectedName);
}
