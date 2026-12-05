// The height tools (heights/, END-TERRAIN-EDITOR-DESIGN.md T2): the commands read once
// (HeightCommandParser), WorldBuilder's brushes in integers on fixture terrains (BrushFalloff,
// HeightBrush: raise, lower, plateau, smooth; TerrainRamp; HeightShaper: the shape commands), the exact
// heights a fixture stroke makes, clamping at 0 and 255, the passability bits by the engine's rule on
// every changed cell, one undo step per stroke and undo back to the same bytes.
#include "commands.h"
#include "heights/brush_falloff.h"
#include "heights/height_brush.h"
#include "heights/height_editor.h"
#include "heights/height_shaper.h"
#include "heights/terrain_ramp.h"
#include "map_document.h"
#include "terrain/cliff_rule.h"
#include "terrain/integer_math.h"
#include "terrain/terrain_encoder.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>
#include <vector>

using namespace end_editor;

namespace {
    // `width` x `height` samples, no border, every one at `step`, the passability bits all clear.
    MapTerrain flatTerrain(std::int32_t width, std::int32_t height, std::uint8_t step) {
        MapTerrain terrain;
        terrain.heightMapVersion = 4;
        terrain.blendTileVersion = 8;
        terrain.width = width;
        terrain.height = height;
        terrain.border = 0;
        terrain.boundaries = {TerrainBoundary{width - 1, height - 1}};
        terrain.heights.assign(std::size_t(width * height), step);
        const auto cells = std::size_t(width * height);
        terrain.tileIndexes.assign(cells, 0);
        terrain.blendTileIndexes.assign(cells, 0);
        terrain.extraBlendTileIndexes.assign(cells, 0);
        terrain.cliffInfoIndexes.assign(cells, 0);
        terrain.cellCliffState.assign(std::size_t((width + 7) / 8 * height), 0);
        terrain.bitmapTileCount = 4;
        terrain.textureClasses = {MapTextureClass{0, 4, 2, 0, "TestGrass"}};
        terrain.blendTiles.resize(1);
        terrain.cliffInfos.resize(1);
        return terrain;
    }

    std::uint8_t heightAt(const MapTerrain& terrain, int x, int y) {
        return terrain.heights.at(std::size_t(y * terrain.width + x));
    }

    // Every cell's stored bit is what the engine's rule says from the heights.
    void checkBitsByRule(const MapTerrain& terrain, int x0, int y0, int x1, int y1) {
        const CliffRule cliffRule;
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                INFO("cell " << x << ", " << y);
                CHECK(cliffRule.cliffState(terrain, x, y) == cliffRule.isCliffFromHeights(terrain, x, y));
            }
        }
    }

    HeightEdit parsedHeight(const std::string& text) {
        auto parsed = commands::parse(text);
        INFO(text);
        REQUIRE(std::holds_alternative<commands::Command>(parsed));
        auto& command = std::get<commands::Command>(parsed);
        REQUIRE(std::holds_alternative<commands::Edit>(command));
        auto& edit = std::get<commands::Edit>(command);
        REQUIRE(std::holds_alternative<HeightEdit>(edit));
        return std::get<HeightEdit>(edit);
    }

    std::string refusal(const std::string& text) {
        auto parsed = commands::parse(text);
        if (const auto* error = std::get_if<commands::Error>(&parsed)) {
            return error->code;
        }
        return "";
    }

    // One brush application at a sample, as a stroke of its own.
    void dab(MapTerrain& terrain, HeightTool heightTool, const HeightToolState& heightToolState, int x, int y) {
        const HeightBrush heightBrush;
        HeightStroke heightStroke;
        heightBrush.begin(terrain, heightTool, heightStroke);
        heightBrush.apply(terrain, heightToolState, heightStroke, x, y);
    }

    MapDocument documentOf(const MapTerrain& terrain) {
        MapFile mapFile;
        mapFile.terrain = terrain;
        return MapDocument(std::move(mapFile));
    }
}

TEST_CASE("Height commands: read once, checked before anything runs") {
    CHECK(parsedHeight("terrain.tool\traise") == HeightEdit{UseHeightTool{HeightTool::raise}});
    CHECK(parsedHeight("terrain.tool\tramp") == HeightEdit{UseHeightTool{HeightTool::ramp}});
    CHECK(parsedHeight("terrain.brush\tsquare\t50\t20") == HeightEdit{SetHeightBrush{BrushShape::square, 50, 20}});
    CHECK(parsedHeight("terrain.strength\t2.5") == HeightEdit{SetHeightStrength{2.5f}});
    CHECK(parsedHeight("terrain.target\t20") == HeightEdit{SetHeightTarget{20}});
    CHECK(parsedHeight("terrain.smoothing\t5\t2") == HeightEdit{SetSmoothing{5, 2}});
    CHECK(parsedHeight("terrain.smoothing\t5") == HeightEdit{SetSmoothing{5, 1}});
    CHECK(parsedHeight("terrain.ramp_width\t60") == HeightEdit{SetRampWidth{60}});
    CHECK(parsedHeight("terrain.height\tdisc:100,200,50\tat_least\t15\t20") ==
          HeightEdit{ShapeHeight{ShapeDisc{100, 200, 50}, HeightMode::atLeast, 15, 20}});
    CHECK(parsedHeight("terrain.height\trect:30,40,10,20\tset\t5") ==
          HeightEdit{ShapeHeight{ShapeRectangle{10, 20, 30, 40}, HeightMode::set, 5, 0}});
    CHECK(parsedHeight("terrain.height\tpolygon:0,0;10,0;10,10\traise\t1.25") ==
          HeightEdit{ShapeHeight{ShapePolygon{{{0, 0}, {10, 0}, {10, 10}}}, HeightMode::raise, 1.25f, 0}});
    CHECK(parsedHeight("terrain.height\tpath:40;0,0;100,0\tat_most\t0\t30") ==
          HeightEdit{ShapeHeight{ShapePath{40, {{0, 0}, {100, 0}}}, HeightMode::atMost, 0, 30}});
    CHECK(parsedHeight("terrain.smooth\tdisc:5,5,10\t0.5\t2") == HeightEdit{ShapeSmooth{ShapeDisc{5, 5, 10}, 0.5f, 2}});
    CHECK(parsedHeight("terrain.ramp\t0,0\t100,0,20\t30") ==
          HeightEdit{RampTerrain{RampEnd{0, 0, std::nullopt}, RampEnd{100, 0, 20.0f}, 30}});
    CHECK(parsedHeight("terrain.heights\t0,0\t40\t2\t2\t0,10,5,15") ==
          HeightEdit{GridHeights{0, 0, 40, 2, 2, {0, 10, 5, 15}}});

    CHECK(refusal("terrain.tool\tcliff_texture") == "error:bad_argument");  // a later phase's tool
    CHECK(refusal("terrain.brush\toval\t30\t30") == "error:bad_argument");
    CHECK(refusal("terrain.brush\tround\t600\t30") == "error:bad_argument");  // past 51 samples
    CHECK(refusal("terrain.brush\tround\t30\t300") == "error:bad_argument");  // past 20 samples
    CHECK(refusal("terrain.brush\tround\t30") == "error:missing_argument");
    CHECK(refusal("terrain.strength\t20") == "error:bad_argument");  // past 21 steps
    CHECK(refusal("terrain.target\t160") == "error:bad_argument");
    CHECK(refusal("terrain.smoothing\t11") == "error:bad_argument");
    CHECK(refusal("terrain.smoothing\t2.5") == "error:bad_argument");
    CHECK(refusal("terrain.smoothing\t2\t6") == "error:bad_argument");
    CHECK(refusal("terrain.height\tdisc:1,2\tset\t5") == "error:bad_argument");
    CHECK(refusal("terrain.height\tdisc:1,2,0\tset\t5") == "error:bad_argument");
    CHECK(refusal("terrain.height\tpolygon:0,0;1,1\tset\t5") == "error:bad_argument");  // two points
    CHECK(refusal("terrain.height\tpath:10;0,0\tset\t5") == "error:bad_argument");  // one point
    CHECK(refusal("terrain.height\tcircle:1,2,3\tset\t5") == "error:bad_argument");
    CHECK(refusal("terrain.height\tdisc:1,2,3\tflatten\t5") == "error:bad_argument");
    CHECK(refusal("terrain.height\tdisc:1,2,3\tset\t-1") == "error:bad_argument");
    CHECK(refusal("terrain.height\tdisc:1,2,3\tset") == "error:missing_argument");
    CHECK(refusal("terrain.smooth\tdisc:1,2,3\t1.5") == "error:bad_argument");
    CHECK(refusal("terrain.ramp\t0,0\t0,0\t30") == "error:bad_argument");  // no length
    CHECK(refusal("terrain.ramp\t0,0\t10,0,200\t30") == "error:bad_argument");
    CHECK(refusal("terrain.heights\t0,0\t40\t2\t2\t0,10,5") == "error:bad_argument");  // 3 of 4 values
    CHECK(refusal("terrain.heights\t0,0\t40\t1\t2\t0,10") == "error:bad_argument");  // one column
}

TEST_CASE("Height brush: WorldBuilder's falloff and center in integers") {
    const BrushFalloff brushFalloff;
    // An odd width is centered on the middle of the sample's cell: width 3 is full on the 2 x 2 samples
    // around it (0.71 from the middle), the next ones are 1.58 away, past 1.5 + CLOSE_ENOUGH.
    CHECK(brushFalloff.blend(BrushShape::round, 5, 5, 5, 5, 3, 3) == BrushFalloff::fullWeight);
    CHECK(brushFalloff.blend(BrushShape::round, 5, 5, 6, 6, 3, 3) == BrushFalloff::fullWeight);
    // (7, 5): 1.58 from the middle, 0.08 into a feather of 3: 1 - 0.027 (sqrt in 1/256 of a sample).
    CHECK(brushFalloff.blend(BrushShape::round, 5, 5, 7, 5, 3, 3) == 63829);
    CHECK(brushFalloff.blend(BrushShape::round, 5, 5, 7, 5, 3, 0) == 0);
    // Square: by the larger of the two distances, no CLOSE_ENOUGH.
    CHECK(brushFalloff.blend(BrushShape::square, 5, 5, 7, 7, 3, 0) == BrushFalloff::fullWeight);
    CHECK(brushFalloff.blend(BrushShape::square, 5, 5, 8, 5, 3, 2) == 32768);  // 1 of 2 into the feather
    CHECK(brushFalloff.blend(BrushShape::square, 5, 5, 9, 5, 3, 2) == 0);

    // getCenterIndex: an even width moves the point half a cell, then the sample under it (border 1).
    auto terrain = flatTerrain(20, 20, 0);
    terrain.border = 1;
    std::int32_t x = 0;
    std::int32_t y = 0;
    brushFalloff.centerIndex(terrain, PolygonPoint{24, 36}, 3, x, y);
    CHECK(x == 3);
    CHECK(y == 4);
    brushFalloff.centerIndex(terrain, PolygonPoint{24, 36}, 2, x, y);
    CHECK(x == 3);
    CHECK(y == 5);
    brushFalloff.centerIndex(terrain, PolygonPoint{-500, 5000}, 2, x, y);  // clamped to the map
    CHECK(x == 0);
    CHECK(y == 19);
}

TEST_CASE("Raise and lower: a fixture stroke's exact heights and the passability by the rule") {
    auto terrain = flatTerrain(9, 9, 10);
    HeightToolState heightToolState;
    heightToolState.width = 2;
    heightToolState.feather = 1;
    heightToolState.strength = 4;
    // A painted bit inside the brush's reach and one outside it.
    const CliffRule cliffRule;
    cliffRule.setCliffState(terrain, 5, 5, true);
    cliffRule.setCliffState(terrain, 8, 8, true);
    dab(terrain, HeightTool::raise, heightToolState, 4, 4);
    // Full on the center and its four neighbours (1 sample from it, inside 1 + CLOSE_ENOUGH), the
    // diagonals 0.41 into the feather of 1: floor(0.586 x 4 + 0.5) = 2 steps; the rest as it was.
    std::vector<std::uint8_t> expected(81, 10);
    for (const auto& [x, y]: {std::pair{4, 4}, std::pair{3, 4}, std::pair{5, 4}, std::pair{4, 3}, std::pair{4, 5}}) {
        expected.at(std::size_t(y * 9 + x)) = 14;
    }
    for (const auto& [x, y]: {std::pair{3, 3}, std::pair{5, 3}, std::pair{3, 5}, std::pair{5, 5}}) {
        expected.at(std::size_t(y * 9 + x)) = 12;
    }
    CHECK(terrain.heights == expected);
    CHECK_FALSE(cliffRule.cliffState(terrain, 5, 5));  // recomputed: 2 steps is no cliff
    CHECK(cliffRule.cliffState(terrain, 8, 8));  // outside the brush: kept

    // 21 steps (13.125 world units, past 9.8): the cells between the raised samples and the flat
    // ground become cliffs, the ones on top stay passable.
    auto steep = flatTerrain(9, 9, 10);
    heightToolState.strength = 21;
    dab(steep, HeightTool::raise, heightToolState, 4, 4);
    CHECK(heightAt(steep, 4, 4) == 31);
    CHECK(heightAt(steep, 3, 3) == 22);  // floor(0.586 x 21 + 0.5)
    CHECK(cliffRule.cliffState(steep, 2, 3));  // corners 10..31
    CHECK(cliffRule.cliffState(steep, 4, 2));
    CHECK_FALSE(cliffRule.cliffState(steep, 3, 3));  // corners 22..31
    CHECK_FALSE(cliffRule.cliffState(steep, 2, 2));  // corners 10..22: 7.5 world units
    checkBitsByRule(steep, 0, 0, 8, 8);

    // Lower: the same the other way.
    heightToolState.strength = 4;
    dab(terrain, HeightTool::lower, heightToolState, 4, 4);
    CHECK(terrain.heights == std::vector<std::uint8_t>(81, 10));
}

TEST_CASE("Raise and lower stop at 0 and 255") {
    HeightToolState heightToolState;
    heightToolState.width = 2;
    heightToolState.feather = 0;
    heightToolState.strength = 21;
    auto low = flatTerrain(6, 6, 5);
    dab(low, HeightTool::lower, heightToolState, 3, 3);
    CHECK(heightAt(low, 3, 3) == 0);
    CHECK(heightAt(low, 2, 3) == 0);
    CHECK(heightAt(low, 0, 0) == 5);
    auto high = flatTerrain(6, 6, 250);
    dab(high, HeightTool::raise, heightToolState, 3, 3);
    CHECK(heightAt(high, 3, 3) == 255);
    CHECK(heightAt(high, 0, 0) == 250);
}

TEST_CASE("Plateau pulls towards its height, never back past what the stroke made") {
    auto terrain = flatTerrain(12, 12, 0);
    terrain.heights.at(std::size_t(5 * 12 + 9)) = 60;  // a peak that is above the plateau
    HeightToolState heightToolState;
    heightToolState.width = 3;
    heightToolState.feather = 2;
    heightToolState.target = 32;
    const HeightBrush heightBrush;
    HeightStroke heightStroke;
    heightBrush.begin(terrain, HeightTool::plateau, heightStroke);
    heightBrush.apply(terrain, heightToolState, heightStroke, 5, 5);
    CHECK(heightAt(terrain, 5, 5) == 32);
    CHECK(heightAt(terrain, 6, 6) == 32);
    const auto feathered = heightAt(terrain, 7, 5);  // in the feather: part of the way
    CHECK(feathered > 0);
    CHECK(feathered < 32);
    // The next application further east reaches (7, 5) with less weight; it keeps the higher.
    heightBrush.apply(terrain, heightToolState, heightStroke, 8, 5);
    CHECK(heightAt(terrain, 7, 5) >= feathered);
    // The peak is pulled down to the plateau where the brush is full.
    CHECK(heightAt(terrain, 9, 5) == 32);
    checkBitsByRule(terrain, 0, 0, 11, 11);
}

TEST_CASE("Smooth moves a sample towards the average around it") {
    auto terrain = flatTerrain(11, 11, 10);
    terrain.heights.at(std::size_t(5 * 11 + 5)) = 100;
    HeightToolState heightToolState;
    heightToolState.width = 1;
    heightToolState.smoothRate = 10;  // 50 / 255 a move
    heightToolState.smoothRadius = 1;
    const HeightBrush heightBrush;
    HeightStroke heightStroke;
    heightBrush.begin(terrain, HeightTool::smooth, heightStroke);
    // Width 1 (odd): the brush is around the cell's middle, 0.71 from its four samples, past 0.55: nothing.
    heightBrush.apply(terrain, heightToolState, heightStroke, 5, 5);
    CHECK(heightAt(terrain, 5, 5) == 100);
    heightToolState.width = 2;
    heightBrush.apply(terrain, heightToolState, heightStroke, 5, 5);
    // The average of the 9 around it is 20: 100 x 205 / 255 + 20 x 50 / 255 = 84.3.
    CHECK(heightAt(terrain, 5, 5) == 84);
    heightBrush.apply(terrain, heightToolState, heightStroke, 5, 5);
    CHECK(heightAt(terrain, 5, 5) == 69);  // rate 100 of the heights at the press
    // The shape command: all the way to the average, once.
    auto spike = flatTerrain(11, 11, 10);
    spike.heights.at(std::size_t(5 * 11 + 5)) = 100;
    CHECK(HeightShaper().smooth(spike, ShapeDisc{50, 50, 5}, 255, 1) == 1);
    CHECK(heightAt(spike, 5, 5) == 20);
    CHECK(heightAt(spike, 4, 5) == 10);
}

TEST_CASE("Ramp: a straight slope between its ends, cut down to whole steps") {
    auto terrain = flatTerrain(20, 5, 0);
    const TerrainRamp terrainRamp;
    CHECK(terrainRamp.apply(terrain, RampEnd{20, 20, 0.0f}, RampEnd{120, 20, 10.0f}, 20) == 9);
    // Strictly inside: the samples of y = 20 between x = 20 and 120; height 10 x u, in steps of 0.625
    // cut down: 16 u.
    const std::vector<int> expected{1, 3, 4, 6, 8, 9, 11, 12, 14};
    for (int x = 3; x <= 11; ++x) {
        INFO(x);
        CHECK(int(heightAt(terrain, x, 2)) == expected.at(std::size_t(x - 3)));
        CHECK(heightAt(terrain, x, 1) == 0);
        CHECK(heightAt(terrain, x, 3) == 0);
    }
    CHECK(heightAt(terrain, 2, 2) == 0);
    CHECK(heightAt(terrain, 12, 2) == 0);
    // Without heights the ends are at the ground there.
    auto hill = flatTerrain(20, 5, 0);
    for (int y = 0; y < 5; ++y) {
        hill.heights.at(std::size_t(y * 20 + 15)) = 40;
    }
    CliffRule().initCliffFlagsFromHeights(hill);
    CHECK(terrainRamp.groundSixteenths(hill, 150, 20) == 400);  // 40 steps of 10 sixteenths
    CHECK(terrainRamp.groundSixteenths(hill, 145, 20) == 200);
    terrainRamp.apply(hill, RampEnd{50, 20, std::nullopt}, RampEnd{150, 20, std::nullopt}, 30);
    CHECK(heightAt(hill, 10, 2) == 20);  // halfway: 12.5 world units
    CHECK(heightAt(hill, 10, 1) == 20);  // 10 from the line, inside 15
    checkBitsByRule(hill, 0, 0, 19, 4);
}

TEST_CASE("Shape commands: set, raise, at_least, at_most with a feather; the grid") {
    const HeightShaper heightShaper;
    auto terrain = flatTerrain(21, 21, 0);
    terrain.heights.at(std::size_t(10 * 21 + 18)) = 40;  // a hill east of the disc
    CHECK(heightShaper.height(terrain, ShapeDisc{100, 100, 20}, HeightMode::set, 16, 20) > 0);
    CHECK(heightAt(terrain, 10, 10) == 16);
    CHECK(heightAt(terrain, 12, 10) == 16);  // 20 away: on the edge, inside
    CHECK(heightAt(terrain, 13, 10) == 8);  // 10 into a feather of 20: half
    CHECK(heightAt(terrain, 14, 10) == 0);
    // at_least never cuts the hill, at_most never fills the valley.
    CHECK(heightShaper.height(terrain, ShapeRectangle{150, 80, 200, 120}, HeightMode::atLeast, 30, 0) > 0);
    CHECK(heightAt(terrain, 18, 10) == 40);
    CHECK(heightAt(terrain, 16, 10) == 30);
    CHECK(heightShaper.height(terrain, ShapeRectangle{150, 80, 200, 120}, HeightMode::atMost, 35, 0) > 0);
    CHECK(heightAt(terrain, 18, 10) == 35);
    CHECK(heightAt(terrain, 16, 10) == 30);
    // A polygon and a path.
    heightShaper.height(terrain, ShapePolygon{{{0, 0}, {40, 0}, {0, 40}}}, HeightMode::raise, 5, 0);
    CHECK(heightAt(terrain, 1, 1) == 5);
    CHECK(heightAt(terrain, 3, 3) == 0);  // (30, 30) is outside the triangle
    heightShaper.height(terrain, ShapePath{20, {{0, 200}, {200, 200}}}, HeightMode::set, 3, 0);
    CHECK(heightAt(terrain, 7, 20) == 3);
    CHECK(heightAt(terrain, 7, 19) == 3);  // 10 from the line: on the band's edge
    CHECK(heightAt(terrain, 7, 18) == 0);
    checkBitsByRule(terrain, 0, 0, 20, 20);

    // The grid: 2 x 2 values 40 world units apart, interpolated in x.
    auto gridded = flatTerrain(10, 10, 0);
    CHECK(heightShaper.grid(gridded, 0, 0, 40, 2, 2, {0, 10, 0, 10}) == 25);
    CHECK(heightAt(gridded, 0, 0) == 0);
    CHECK(heightAt(gridded, 2, 3) == 8);  // 5 world units
    CHECK(heightAt(gridded, 4, 4) == 16);
    CHECK(heightAt(gridded, 5, 4) == 0);  // outside the grid
}

TEST_CASE("A stroke is one undo step; undone, the terrain's bytes are the same again") {
    auto document = documentOf(flatTerrain(40, 40, 20));
    const auto asRead = document.terrain();
    const TerrainEncoder terrainEncoder;
    const auto heightBytes = terrainEncoder.encodeHeightMapData(asRead);
    const auto blendBytes = terrainEncoder.encodeBlendTileData(asRead);
    const HeightEditor heightEditor;
    HeightToolState heightToolState;
    heightToolState.strength = 21;
    HeightStroke heightStroke;
    // A press and a drag over 30 samples, across 32 x 32 blocks; raise applies at most every 60 ms.
    document.begin();
    heightEditor.beginStroke(document, HeightTool::raise, heightStroke);
    std::int64_t milliseconds = 0;
    int applied = 0;
    for (int step = 0; step < 30; ++step) {
        applied += heightEditor.applyBrush(document,
                                           heightToolState,
                                           heightStroke,
                                           PolygonPoint{float(50 + 10 * step), 150},
                                           milliseconds);
        milliseconds += 30;
    }
    const auto heightOutcome = heightEditor.endStroke(document, heightStroke);
    document.commit();
    CHECK(applied == 15);
    CHECK(heightOutcome.done);
    CHECK(heightOutcome.note.find("Raise: ") == 0);
    CHECK(heightOutcome.note.find("became impassable") != std::string::npos);
    CHECK(document.undoCount() == 1);
    CHECK(document.terrain() != asRead);
    checkBitsByRule(document.terrain(), 0, 0, 39, 39);
    const auto changed = document.takeChangedTerrain();
    REQUIRE(changed.has_value());
    CHECK(changed->x0 <= 4);
    CHECK(changed->x1 >= 34);
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(terrainEncoder.encodeHeightMapData(document.terrain()) == heightBytes);
    CHECK(terrainEncoder.encodeBlendTileData(document.terrain()) == blendBytes);
    CHECK(document.takeChangedTerrain().has_value());  // the undo's blocks, for the view

    // A shape command is one step too, and so is its undo.
    HeightToolState settings;
    CHECK(
        heightEditor.run(HeightEdit{ShapeHeight{ShapeDisc{200, 200, 50}, HeightMode::set, 40, 30}}, document, settings)
            .done);
    CHECK(document.undoCount() == 1);
    CHECK(heightAt(document.terrain(), 20, 20) == 64);
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    // Outside the map: refused, no step.
    const auto outside = heightEditor.run(HeightEdit{ShapeHeight{ShapeDisc{5000, 5000, 10}, HeightMode::set, 40, 0}},
                                          document,
                                          settings);
    CHECK(outside.error);
    CHECK(document.undoCount() == 0);
}
