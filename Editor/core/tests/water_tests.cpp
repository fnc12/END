// The map's water (water/): the commands read once (WaterCommandParser), WorldBuilder's water fill on
// fixture basins (WaterTracer: the trace and the spacing of its points), and which water a point is in
// as the game finds it (WaterLocator: TerrainLogic::getWaterHandle and isUnderwater).
#include "commands.h"
#include "water/water_locator.h"
#include "water/water_tracer.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <variant>
#include <vector>

using namespace end_editor;

namespace {
    using Point = WaterTracer::Point;

    // 12 x 10 samples with a border of 1, all at height step 32 (20 world units) but a basin of
    // samples 3..8 by 3..6 at 0: the playable world (0, 0) is sample (1, 1).
    MapTerrain basin() {
        MapTerrain mapTerrain;
        mapTerrain.width = 12;
        mapTerrain.height = 10;
        mapTerrain.border = 1;
        mapTerrain.heights.assign(120, 32);
        for (int y = 3; y <= 6; ++y) {
            for (int x = 3; x <= 8; ++x) {
                mapTerrain.heights.at(std::size_t(y * 12 + x)) = 0;
            }
        }
        return mapTerrain;
    }

    WaterEdit parsedWater(const std::string& text) {
        auto parsed = commands::parse(text);
        INFO(text);
        REQUIRE(std::holds_alternative<commands::Command>(parsed));
        auto& command = std::get<commands::Command>(parsed);
        REQUIRE(std::holds_alternative<commands::Edit>(command));
        auto& edit = std::get<commands::Edit>(command);
        REQUIRE(std::holds_alternative<WaterEdit>(edit));
        return std::get<WaterEdit>(edit);
    }

    std::string refusal(const std::string& text) {
        auto parsed = commands::parse(text);
        if (const auto* error = std::get_if<commands::Error>(&parsed)) {
            return error->code;
        }
        return "";
    }
}

TEST_CASE("Water commands: read once, checked before anything runs") {
    CHECK(parsedWater("terrain.tool\twater") == WaterEdit{UseWaterTool{}});
    CHECK(parsedWater("water.mode\tfill") == WaterEdit{ChooseWaterToolMode{WaterToolMode::fill}});
    CHECK(parsedWater("water.mode\tarea") == WaterEdit{ChooseWaterToolMode{WaterToolMode::area}});
    CHECK(parsedWater("water.tool_height\t12.5") == WaterEdit{SetWaterToolHeight{12.5f}});
    CHECK(parsedWater("water.area\tSea\t6.25\tpolygon:0,0;4800,0;4800,4000;0,4000") ==
          WaterEdit{SetWaterArea{
              "Sea",
              6.25f,
              {PolygonPoint{0, 0}, PolygonPoint{4800, 0}, PolygonPoint{4800, 4000}, PolygonPoint{0, 4000}}}});
    // A rectangle is its four corners, counterclockwise from the lower left, whichever corners are given.
    CHECK(parsedWater("water.area\t\t10\trect:300,200,100,50") ==
          WaterEdit{SetWaterArea{
              "",
              10,
              {PolygonPoint{100, 50}, PolygonPoint{300, 50}, PolygonPoint{300, 200}, PolygonPoint{100, 200}}}});
    CHECK(parsedWater("water.fill\tLake\t25,30\t9") == WaterEdit{FillWaterArea{"Lake", PolygonPoint{25, 30}, 9, 20}});
    CHECK(parsedWater("water.fill\tLake\t25,30\t9\t40") ==
          WaterEdit{FillWaterArea{"Lake", PolygonPoint{25, 30}, 9, 40}});
    CHECK(parsedWater("water.height\tSea\t159.375") == WaterEdit{SetWaterHeight{"Sea", 159.375f}});

    CHECK(refusal("terrain.tool\tcliff_texture") == "error:bad_argument");  // the later phases' tools
    CHECK(refusal("terrain.tool") == "error:missing_argument");
    CHECK(refusal("water.mode\tflood") == "error:bad_argument");
    CHECK(refusal("water.tool_height\t-1") == "error:bad_argument");
    CHECK(refusal("water.tool_height\t160") == "error:bad_argument");  // above the highest ground, 159.375
    CHECK(refusal("water.area\tSea\t6") == "error:missing_argument");
    CHECK(refusal("water.area\tSea\tdeep\tpolygon:0,0;10,0;10,10") == "error:bad_argument");
    CHECK(refusal("water.area\tSea\t6\t0,0;10,0;10,10") == "error:bad_argument");  // no shape kind
    CHECK(refusal("water.area\tSea\t6\tpolygon:0,0;10;10,10") == "error:bad_argument");
    CHECK(refusal("water.area\tSea\t6\trect:0,0,10") == "error:bad_argument");
    CHECK(refusal("water.area\tSea\t6\trect:0,0,0,10") == "error:bad_argument");  // no inside
    CHECK(refusal("water.fill\tLake\t25\t9") == "error:bad_argument");
    CHECK(refusal("water.fill\tLake\t25,30") == "error:missing_argument");
    CHECK(refusal("water.fill\tLake\t25,30\t9\t0") == "error:bad_argument");  // the spacing must be 1 or more
    CHECK(refusal("water.height\tSea") == "error:missing_argument");
    CHECK(refusal("water.flood\tSea") == "error:unknown_command");
}

TEST_CASE("Water fill: WorldBuilder's trace around a fixture basin") {
    const auto mapTerrain = basin();
    const WaterTracer waterTracer;
    // Water at 10 over the basin (ground 0) between walls at 20: the outline crosses each wall between
    // its two samples, where the water meets the slope (truncated to whole units the way ICoord3D does:
    // 15 and 74 between 10 and 20, 70 and 80; 15 and 54 between 10 and 20, 50 and 60).
    const std::vector<Point> traced{{15, 30, 10}, {15, 40, 10}, {15, 50, 10}, {20, 54, 10}, {30, 54, 10}, {40, 54, 10},
                                    {50, 54, 10}, {60, 54, 10}, {70, 54, 10}, {74, 50, 10}, {74, 40, 10}, {74, 30, 10},
                                    {74, 20, 10}, {70, 15, 10}, {60, 15, 10}, {50, 15, 10}, {40, 15, 10}, {30, 15, 10},
                                    {20, 15, 10}, {15, 20, 10}, {15, 30, 10}};
    CHECK(waterTracer.trace(mapTerrain, PolygonPoint{40, 30}, 10) == traced);
    // The same from any wet point of the basin.
    CHECK(waterTracer.trace(mapTerrain, PolygonPoint{65, 45}, 10).size() == traced.size());
    // Thinned to WorldBuilder's spacing of 20.
    const std::vector<Point> spaced{{15, 30, 10},
                                    {15, 50, 10},
                                    {33, 54, 10},
                                    {53, 54, 10},
                                    {72, 51, 10},
                                    {74, 32, 10},
                                    {68, 15, 10},
                                    {48, 15, 10},
                                    {28, 15, 10},
                                    {15, 24, 10}};
    CHECK(waterTracer.fill(mapTerrain, PolygonPoint{40, 30}, 10, 20) == spaced);
    // Every point at the water's height.
    for (const auto& point: waterTracer.fill(mapTerrain, PolygonPoint{40, 30}, 10, 20)) {
        CHECK(point.at(2) == 10);
    }

    // Dry ground, or a point off the map: no fill (WorldBuilder makes none).
    CHECK_FALSE(waterTracer.wetAt(mapTerrain, PolygonPoint{5, 5}, 10));
    CHECK(waterTracer.trace(mapTerrain, PolygonPoint{5, 5}, 10).empty());
    CHECK(waterTracer.trace(mapTerrain, PolygonPoint{40, 30}, 0).empty());  // water at 0 is below 0 + 0.01
    CHECK(waterTracer.trace(mapTerrain, PolygonPoint{200, 30}, 10).empty());  // the last sample column has no cell
}

TEST_CASE("Water fill: water that reaches the map's edge runs along it") {
    auto mapTerrain = basin();
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x <= 4; ++x) {
            mapTerrain.heights.at(std::size_t(y * 12 + x)) = 0;
        }
    }
    const WaterTracer waterTracer;
    const auto traced = waterTracer.trace(mapTerrain, PolygonPoint{10, 30}, 10);
    // The west half is wet from the south edge to the north edge: the outline takes the map's corners
    // (sample 0 is world -10 with the border of 1, the last row world 80).
    const std::vector<Point> expected{
        {-10, 80, 10}, {34, 80, 10}, {34, 70, 10}, {34, 60, 10}, {40, 54, 10},  {50, 54, 10},   {60, 54, 10},
        {70, 54, 10},  {74, 50, 10}, {74, 40, 10}, {74, 30, 10}, {74, 20, 10},  {70, 15, 10},   {60, 15, 10},
        {50, 15, 10},  {40, 15, 10}, {34, 10, 10}, {34, 0, 10},  {34, -10, 10}, {-10, -10, 10}, {-10, 80, 10}};
    CHECK(traced == expected);
}

TEST_CASE("Water: which water area a point is in, as the game finds it") {
    const WaterLocator waterLocator;
    MapPolygon sea;
    sea.id = 1;
    sea.name = "Sea";
    sea.water = true;
    sea.points = {{0, 0, 6}, {100, 0, 6}, {100, 100, 6}, {0, 100, 6}};
    MapPolygon lake = sea;
    lake.id = 2;
    lake.name = "Lake";
    lake.points = {{20, 20, 9}, {40, 20, 9}, {40, 40, 9}, {20, 40, 9}};
    MapPolygon area = sea;
    area.id = 3;
    area.name = "Strait";
    area.water = false;
    area.points = {{0, 0, 50}, {100, 0, 50}, {100, 100, 50}};
    const std::vector<MapPolygon> polygons{sea, lake, area};

    REQUIRE(waterLocator.waterAt(polygons, 50, 50) != nullptr);
    CHECK(waterLocator.waterAt(polygons, 50, 50)->name == "Sea");
    // Where two hold the point, the higher one (an area without the water flag never counts).
    CHECK(waterLocator.waterAt(polygons, 30, 30)->name == "Lake");
    CHECK(waterLocator.waterAt(polygons, 150, 50) == nullptr);
    // The point is rounded to whole units first (REAL_TO_INT_FLOOR(x + 0.5)): 100.4 is 100, on the east
    // edge, which is inside; 100.6 is 101, outside the bounds.
    CHECK(waterLocator.waterAt(polygons, 100.4f, 50) != nullptr);
    CHECK(waterLocator.waterAt(polygons, 100.6f, 50) == nullptr);
    // PolygonTrigger::pointInTrigger (a ray to +x, an edge counted when the point's y is above its lower
    // end and not above its upper one): the east and north edges are in, the west and south ones out.
    CHECK(waterLocator.pointInTrigger(sea, 100, 50));
    CHECK(waterLocator.pointInTrigger(sea, 50, 100));
    CHECK_FALSE(waterLocator.pointInTrigger(sea, 0, 50));
    CHECK_FALSE(waterLocator.pointInTrigger(sea, 50, 0));
    CHECK(waterLocator.waterHeight(lake) == 9);
    // A water area below 0 is never found (getWaterHandle starts at 0 and takes >=).
    MapPolygon deep = sea;
    deep.points = {{0, 0, -5}, {100, 0, -5}, {100, 100, -5}, {0, 100, -5}};
    CHECK(waterLocator.waterAt(std::vector<MapPolygon>{deep}, 50, 50) == nullptr);
}
