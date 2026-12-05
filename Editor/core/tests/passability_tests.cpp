// Passability and cliff textures (passability/, textures/cliff_texture_mapper.h; END-TERRAIN-EDITOR-DESIGN.md
// T5): the commands read once (PassabilityCommandParser, the cliff_texture tool and command); painted bits
// written in BlendTileData version 8's rows; the shape command and a brush stroke one undo step each, undone to
// the same bytes; the overlay's triangles; WorldBuilder's cliff texture rules on fixtures (doCliffAdjustment's
// stretched coordinates, the neighbours joined across the texture's wrap, the flat cells matched, a single
// painted tile joining stretched cells), one undo step.
#include "commands.h"
#include "map_document.h"
#include "map_editor.h"
#include "passability/passability_editor.h"
#include "terrain/cliff_rule.h"
#include "terrain/terrain_encoder.h"
#include "terrain_atlas_layout.h"
#include "terrain_chunk_builder.h"
#include "textures/cliff_texture_mapper.h"
#include "textures/texture_editor.h"
#include "textures/texture_painter.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>

using namespace end_editor;

namespace {
    // `width` x `height` samples, no border, every sample `height` steps, every cell the class TestA (2 x 2
    // tiles), no blends, no cliff infos but the unused slot 0, every bit clear.
    MapTerrain flatTerrain(std::int32_t width, std::int32_t height, std::uint8_t sampleHeight) {
        MapTerrain terrain;
        terrain.heightMapVersion = 4;
        terrain.blendTileVersion = 8;
        terrain.width = width;
        terrain.height = height;
        terrain.boundaries = {TerrainBoundary{width - 1, height - 1}};
        const auto cells = std::size_t(width) * std::size_t(height);
        terrain.heights.assign(cells, sampleHeight);
        terrain.tileIndexes.assign(cells, 0);
        terrain.blendTileIndexes.assign(cells, 0);
        terrain.extraBlendTileIndexes.assign(cells, 0);
        terrain.cliffInfoIndexes.assign(cells, 0);
        terrain.cellCliffState.assign(std::size_t((width + 7) / 8 * height), 0);
        terrain.bitmapTileCount = 8;
        terrain.textureClasses = {MapTextureClass{0, 4, 2, 0, "TestA"}, MapTextureClass{4, 4, 2, 0, "TestB"}};
        terrain.blendTiles.resize(1);
        terrain.cliffInfos.resize(1);
        TexturePainter texturePainter(terrain, true);
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                texturePainter.setTileIndex(x, y, 0);
            }
        }
        return terrain;
    }

    // A wall: samples x >= wallX are `high` steps, the others 16; the cells of column wallX - 1 are steep.
    MapTerrain walledTerrain(std::int32_t width, std::int32_t height, std::int32_t wallX, std::uint8_t high) {
        auto terrain = flatTerrain(width, height, 16);
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = wallX; x < width; ++x) {
                terrain.heights.at(std::size_t(y * width + x)) = high;
            }
        }
        CliffRule().initCliffFlagsFromHeights(terrain);
        return terrain;
    }

    MapDocument documentOf(const MapTerrain& terrain) {
        MapFile mapFile;
        mapFile.terrain = terrain;
        return MapDocument(std::move(mapFile));
    }

    PassabilityEdit parsedPassability(const std::string& text) {
        auto parsed = commands::parse(text);
        INFO(text);
        REQUIRE(std::holds_alternative<commands::Command>(parsed));
        auto& command = std::get<commands::Command>(parsed);
        REQUIRE(std::holds_alternative<commands::Edit>(command));
        auto& edit = std::get<commands::Edit>(command);
        REQUIRE(std::holds_alternative<PassabilityEdit>(edit));
        return std::get<PassabilityEdit>(edit);
    }

    TextureEdit parsedTexture(const std::string& text) {
        auto parsed = commands::parse(text);
        INFO(text);
        REQUIRE(std::holds_alternative<commands::Command>(parsed));
        auto& edit = std::get<commands::Edit>(std::get<commands::Command>(parsed));
        REQUIRE(std::holds_alternative<TextureEdit>(edit));
        return std::get<TextureEdit>(edit);
    }

    std::string refusal(const std::string& text) {
        auto parsed = commands::parse(text);
        if (const auto* error = std::get_if<commands::Error>(&parsed)) {
            return error->code;
        }
        return "";
    }

    // The bit of cell (x, y) as BlendTileData version 8 writes it: after the data size and the four arrays of
    // int16, rows of (width + 7) / 8 bytes, the cell's bit 1 << (x & 7) of byte x >> 3.
    bool writtenBit(const MapTerrain& terrain, std::int32_t x, std::int32_t y) {
        const auto bytes = TerrainEncoder().encodeBlendTileData(terrain);
        const auto rowBytes = std::size_t((terrain.width + 7) / 8);
        const auto offset = 4 + 8 * std::size_t(terrain.width) * std::size_t(terrain.height);
        const auto byte = std::uint8_t(bytes.at(offset + std::size_t(y) * rowBytes + std::size_t(x >> 3)));
        return (byte & (1 << (x & 7))) != 0;
    }

    const MapCliffInfo& cliffInfoAt(const MapTerrain& terrain, std::int32_t x, std::int32_t y) {
        return terrain.cliffInfos.at(std::size_t(terrain.cliffInfoIndexes.at(std::size_t(y * terrain.width + x))));
    }

    std::int16_t cliffIndexAt(const MapTerrain& terrain, std::int32_t x, std::int32_t y) {
        return terrain.cliffInfoIndexes.at(std::size_t(y * terrain.width + x));
    }
}

TEST_CASE("Passability commands: read once, checked before anything runs") {
    CHECK(parsedPassability("terrain.tool\tpassability") == PassabilityEdit{UsePassabilityTool{}});
    CHECK(parsedPassability("terrain.passability_mode\tpassable") ==
          PassabilityEdit{SetPassabilityMode{PassabilityMode::passable}});
    CHECK(parsedPassability("terrain.passability_mode\timpassable") ==
          PassabilityEdit{SetPassabilityMode{PassabilityMode::impassable}});
    CHECK(parsedPassability("terrain.passability_overlay\t1") == PassabilityEdit{ShowPassability{true}});
    CHECK(parsedPassability("terrain.passability_overlay\t0") == PassabilityEdit{ShowPassability{false}});
    CHECK(parsedPassability("terrain.passability\trect:0,0,100,50\timpassable") ==
          PassabilityEdit{PaintPassability{ShapeRectangle{0, 0, 100, 50}, PassabilityMode::impassable}});
    CHECK(parsedPassability("terrain.passability\tdisc:10,20,30\tauto") ==
          PassabilityEdit{PaintPassability{ShapeDisc{10, 20, 30}, PassabilityMode::fromHeights}});
    CHECK(parsedTexture("terrain.tool\tcliff_texture") == TextureEdit{UseTextureTool{TextureTool::cliffTexture}});
    CHECK(parsedTexture("terrain.cliff_texture\t15,25") == TextureEdit{AdjustCliffTexture{15, 25}});

    CHECK(refusal("terrain.passability_mode") == "error:missing_argument");
    CHECK(refusal("terrain.passability_mode\tauto") == "error:bad_argument");  // the brush: WorldBuilder's two
    CHECK(refusal("terrain.passability_overlay\tyes") == "error:bad_argument");
    CHECK(refusal("terrain.passability\tdisc:1,2,3") == "error:missing_argument");
    CHECK(refusal("terrain.passability\toval:1,2\timpassable") == "error:bad_argument");
    CHECK(refusal("terrain.passability\tdisc:1,2,3\tcliff") == "error:bad_argument");
    CHECK(refusal("terrain.cliff_texture\t15") == "error:bad_argument");
    // The tool, its mode and the overlay need no map; the commands do.
    CHECK_FALSE(commands::needsMap(commands::Edit{PassabilityEdit{UsePassabilityTool{}}}));
    CHECK_FALSE(commands::needsMap(commands::Edit{PassabilityEdit{ShowPassability{true}}}));
    CHECK_FALSE(commands::needsMap(commands::Edit{PassabilityEdit{SetPassabilityMode{PassabilityMode::passable}}}));
    CHECK(commands::needsMap(
        commands::Edit{PassabilityEdit{PaintPassability{ShapeDisc{1, 2, 3}, PassabilityMode::passable}}}));
    CHECK(commands::needsMap(commands::Edit{TextureEdit{AdjustCliffTexture{1, 2}}}));
}

TEST_CASE("terrain.passability: the bits written in version 8's rows, one undo step, undone to the same bytes") {
    // 20 x 12 samples: rows of 3 bytes, so a wall across x 8..10 crosses a byte boundary.
    auto document = documentOf(flatTerrain(20, 12, 16));
    const auto asRead = document.terrain();
    const TerrainEncoder terrainEncoder;
    const auto blendBytes = terrainEncoder.encodeBlendTileData(asRead);
    const PassabilityEditor passabilityEditor;
    PassabilityToolState passabilityToolState;

    // A painted wall on flat ground: the cells whose middle is in x 80..110 (cells 8, 9, 10), y 0..120.
    const auto wall = passabilityEditor.run(
        PassabilityEdit{PaintPassability{ShapeRectangle{80, 0, 110, 120}, PassabilityMode::impassable}},
        document,
        passabilityToolState);
    CHECK(wall.done);
    CHECK(wall.note == "Passability: impassable: 33 cells became impassable (cliff), 0 passable");
    CHECK(document.undoCount() == 1);
    const auto& terrain = document.terrain();
    const CliffRule cliffRule;
    for (std::int32_t y = 0; y < 11; ++y) {
        for (std::int32_t x = 0; x < 19; ++x) {
            INFO("cell " << x << "," << y);
            const bool expected = x >= 8 && x <= 10;
            CHECK(cliffRule.cliffState(terrain, x, y) == expected);
            CHECK(writtenBit(terrain, x, y) == expected);
            CHECK_FALSE(cliffRule.isCliffFromHeights(terrain, x, y));  // flat: the rule says passable
        }
    }
    CHECK(terrain.heights == asRead.heights);  // only the bits
    CHECK(terrain.tileIndexes == asRead.tileIndexes);
    CHECK_FALSE(document.texturesEdited());
    CHECK(document.takeChangedTerrain().has_value());  // the view's chunks show the overlay again

    // The same again changes nothing: no step.
    CHECK_FALSE(
        passabilityEditor
            .run(PassabilityEdit{PaintPassability{ShapeRectangle{80, 0, 110, 120}, PassabilityMode::impassable}},
                 document,
                 passabilityToolState)
            .done);
    CHECK(document.undoCount() == 1);
    // A shape off the map: refused.
    CHECK(passabilityEditor
              .run(PassabilityEdit{PaintPassability{ShapeDisc{5000, 5000, 10}, PassabilityMode::passable}},
                   document,
                   passabilityToolState)
              .error);

    // auto: the engine's rule again (the painted wall goes).
    const auto automatic = passabilityEditor.run(
        PassabilityEdit{PaintPassability{ShapeRectangle{0, 0, 200, 120}, PassabilityMode::fromHeights}},
        document,
        passabilityToolState);
    CHECK(automatic.note == "Passability by the engine's rule: 0 cells became impassable (cliff), 33 passable");
    CHECK(document.terrain() == asRead);
    CHECK(document.undoCount() == 2);
    REQUIRE(document.undo());
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(terrainEncoder.encodeBlendTileData(document.terrain()) == blendBytes);

    // Passable on a steep slope: the stored bit cleared though the rule says cliff.
    auto steepDocument = documentOf(walledTerrain(20, 12, 10, 48));
    const auto steepRead = steepDocument.terrain();
    CHECK(cliffRule.cliffState(steepRead, 9, 5));
    CHECK(passabilityEditor
              .run(PassabilityEdit{PaintPassability{ShapeRectangle{90, 40, 100, 60}, PassabilityMode::passable}},
                   steepDocument,
                   passabilityToolState)
              .note == "Passability: passable: 0 cells became impassable (cliff), 2 passable");
    CHECK_FALSE(cliffRule.cliffState(steepDocument.terrain(), 9, 4));
    CHECK_FALSE(cliffRule.cliffState(steepDocument.terrain(), 9, 5));
    CHECK_FALSE(writtenBit(steepDocument.terrain(), 9, 5));
    CHECK(cliffRule.isCliffFromHeights(steepDocument.terrain(), 9, 5));
    CHECK(cliffRule.cliffState(steepDocument.terrain(), 9, 6));
    REQUIRE(steepDocument.undo());
    CHECK(steepDocument.terrain() == steepRead);
}

TEST_CASE("The Passability brush: a stroke is one undo step, the overlay shown while it is the tool") {
    auto document = documentOf(flatTerrain(40, 40, 16));
    const auto asRead = document.terrain();
    const auto blendBytes = TerrainEncoder().encodeBlendTileData(asRead);
    MapEditor mapEditor(MapEditor::Game{});
    mapEditor.open(&document, {"team"}, "team", {});
    CHECK_FALSE(mapEditor.state().passabilityVisible());
    CHECK(mapEditor.run(commands::Edit{PassabilityEdit{UsePassabilityTool{}}}));
    CHECK(mapEditor.state().tool == "passability");
    CHECK(mapEditor.state().passabilityVisible());
    CHECK(mapEditor.state().passabilityToolState.passabilityMode == PassabilityMode::impassable);
    // A square brush 1 cell wide (WorldBuilder's Tile tool) along y 150 from x 100 to 300: cells 10..30 of row 15.
    CHECK(mapEditor.run(commands::Edit{HeightEdit{SetHeightBrush{BrushShape::square, 10, 0}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{105, 155}, {}, {}}}));
    CHECK(mapEditor.state().gesture == "passability");
    CHECK(mapEditor.run(commands::Edit{commands::Drag{commands::Point{305, 155}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Release{}}));
    CHECK(mapEditor.state().note == "Passability brush: impassable: 21 cells became impassable (cliff), 0 passable");
    CHECK(document.undoCount() == 1);
    const CliffRule cliffRule;
    for (int x = 9; x <= 31; ++x) {
        INFO("cell " << x);
        CHECK(cliffRule.cliffState(document.terrain(), x, 15) == (x >= 10 && x <= 30));
    }
    CHECK_FALSE(cliffRule.cliffState(document.terrain(), 20, 14));
    CHECK_FALSE(cliffRule.cliffState(document.terrain(), 20, 16));

    // The overlay's triangles: those of the impassable cells, the same corners as the ground's.
    TerrainAtlasLayout terrainAtlasLayout;
    terrainAtlasLayout.slots.resize(3);
    terrainAtlasLayout.tileClass = {0, 0, 0, 0, 1, 1, 1, 1};
    int missingTiles = 0;
    const auto terrainChunk = TerrainChunkBuilder().build(document.terrain(), terrainAtlasLayout, 0, 0, missingTiles);
    CHECK(terrainChunk.impassableIndices.size() == 21 * 6);
    // Cell (10, 15) is the 15 * 32 + 10th of the chunk: its two triangles.
    const auto first = std::uint32_t((15 * 32 + 10) * 4);
    CHECK(std::vector<std::uint32_t>(terrainChunk.impassableIndices.begin(),
                                     terrainChunk.impassableIndices.begin() + 6) ==
          std::vector<std::uint32_t>(terrainChunk.indices.begin() + std::ptrdiff_t((15 * 32 + 10) * 6),
                                     terrainChunk.indices.begin() + std::ptrdiff_t((15 * 32 + 10) * 6 + 6)));
    CHECK(terrainChunk.impassableIndices.front() >= first);

    // Passable takes them away again; the stroke and its undo.
    CHECK(mapEditor.run(commands::Edit{PassabilityEdit{SetPassabilityMode{PassabilityMode::passable}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{205, 155}, {}, {}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Release{}}));
    CHECK(mapEditor.state().note == "Passability brush: passable: 0 cells became impassable (cliff), 1 passable");
    CHECK(document.undoCount() == 2);
    // A stroke that changes nothing (the cells are passable already): no step.
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{205, 155}, {}, {}}}));
    CHECK_FALSE(mapEditor.run(commands::Edit{commands::Release{}}));
    CHECK(document.undoCount() == 2);
    // A shape command while a stroke is open waits for its release.
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{5, 5}, {}, {}}}));
    CHECK_FALSE(mapEditor.run(
        commands::Edit{PassabilityEdit{PaintPassability{ShapeDisc{100, 100, 30}, PassabilityMode::impassable}}}));
    CHECK(mapEditor.state().note == "Finish the stroke first");
    mapEditor.run(commands::Edit{commands::Release{}});
    CHECK(mapEditor.run(commands::Edit{commands::Undo{}}));
    CHECK(mapEditor.run(commands::Edit{commands::Undo{}}));
    CHECK(document.terrain() == asRead);
    CHECK(TerrainEncoder().encodeBlendTileData(document.terrain()) == blendBytes);

    // The overlay stays on for the other tools once switched on.
    CHECK(mapEditor.run(commands::Edit{TextureEdit{UseTextureTool{TextureTool::paint}}}));
    CHECK_FALSE(mapEditor.state().passabilityVisible());
    CHECK(mapEditor.run(commands::Edit{PassabilityEdit{ShowPassability{true}}}));
    CHECK(mapEditor.state().passabilityVisible());
}

TEST_CASE("Cliff texture: WorldBuilder's doCliffAdjustment on a fixture wall") {
    // 8 x 8 samples; samples x >= 4 are 48 steps, the others 16: the cells of column 3 rise 32 steps (20 world
    // units) from west to east, steep; the others flat.
    auto terrain = walledTerrain(8, 8, 4, 48);
    TexturePainter texturePainter(terrain, true);
    CliffTextureMapper cliffTextureMapper(terrain, texturePainter);
    REQUIRE(cliffTextureMapper.adjust(3, 3));
    CHECK_FALSE(cliffTextureMapper.cliffInfosFull());

    // The clicked cell, worked out by hand from WorldBuilder's code: the class is 2 tiles wide, 0.0625 of the
    // 2048 atlas; u starts at its middle, 0.03125, and runs along the wall (south to north) a cell (1/64) per
    // cell; v falls 1/64 per 10 world units of height; then every v moves so the region is centered on the
    // texture (-0.015625).
    const auto& clicked = cliffInfoAt(terrain, 3, 3);
    CHECK(clicked.tile == 0);
    CHECK(clicked.flip == 1);
    CHECK(clicked.mutant == 0);
    CHECK(
        clicked.uv ==
        std::array<float, 8>{0.03125f, -0.015625f, 0.03125f, -0.046875f, 0.015625f, -0.046875f, 0.015625f, -0.015625f});
    // Its northern neighbour continues the texture: its south edge is the clicked cell's north edge.
    const auto& north = cliffInfoAt(terrain, 3, 4);
    CHECK(north.uv.at(0) == clicked.uv.at(6));
    CHECK(north.uv.at(2) == clicked.uv.at(4));
    CHECK(north.uv.at(1) == clicked.uv.at(7));
    CHECK(north.uv.at(3) == clicked.uv.at(5));
    CHECK(north.uv.at(4) == 0.0f);
    CHECK(north.uv.at(6) == 0.0f);
    // Two cells north the u passes the texture's edge: it wraps to the other side of the class's 0.0625.
    const auto& wrapped = cliffInfoAt(terrain, 3, 5);
    CHECK(wrapped.uv.at(0) == 0.0625f);
    CHECK(wrapped.uv.at(6) == 0.046875f);
    // Every cell of the wall is stretched, the flat cells next to it take coordinates joining it, those
    // further away stay as they were.
    for (std::int32_t y = 0; y < 7; ++y) {
        INFO("row " << y);
        CHECK(cliffIndexAt(terrain, 3, y) != 0);
        CHECK(cliffIndexAt(terrain, 2, y) != 0);
        CHECK(cliffIndexAt(terrain, 4, y) != 0);
        CHECK(cliffIndexAt(terrain, 0, y) == 0);
        CHECK(cliffIndexAt(terrain, 6, y) == 0);
    }
    // The flat cell west of the clicked one: its east edge is the clicked cell's west edge.
    const auto& west = cliffInfoAt(terrain, 2, 3);
    CHECK(west.uv.at(2) == clicked.uv.at(0));
    CHECK(west.uv.at(4) == clicked.uv.at(6));
    // The same work again gives the same coordinates (the same bytes on every platform).
    auto again = walledTerrain(8, 8, 4, 48);
    TexturePainter againPainter(again, true);
    CliffTextureMapper(again, againPainter).adjust(3, 3);
    CHECK(again == terrain);

    // Flat ground: nothing to stretch. A cell of no class of the map: refused.
    auto flat = flatTerrain(8, 8, 16);
    TexturePainter flatPainter(flat, true);
    CHECK(CliffTextureMapper(flat, flatPainter).adjust(3, 3));
    CHECK(flat == flatTerrain(8, 8, 16));
    flat.tileIndexes.at(3 * 8 + 3) = 100 << 2;
    TexturePainter strangePainter(flat, true);
    CHECK_FALSE(CliffTextureMapper(flat, strangePainter).adjust(3, 3));

    // A map whose cliff info table is empty (some shipped maps say 0) gets the unused slot 0 first.
    auto empty = walledTerrain(8, 8, 4, 48);
    empty.cliffInfos.clear();
    TexturePainter emptyPainter(empty, true);
    CliffTextureMapper(empty, emptyPainter).adjust(3, 3);
    CHECK(empty.cliffInfos.size() == terrain.cliffInfos.size());
    CHECK(empty.cliffInfos.at(0) == MapCliffInfo{});
}

TEST_CASE(
    "Cliff texture: a single painted tile joins the stretched cells next to it (updateFlatCellForAdjacentCliffs)") {
    auto terrain = walledTerrain(8, 8, 4, 48);
    {
        TexturePainter texturePainter(terrain, true);
        CliffTextureMapper(terrain, texturePainter).adjust(3, 3);
    }
    const auto stretched = terrain;
    // A brush wider than a cell (WorldBuilder's Big Tile): the painted cell loses its stretching.
    TexturePainter texturePainter(terrain, true);
    texturePainter.setTileIndex(2, 3, 0);
    CHECK(cliffIndexAt(terrain, 2, 3) == 0);
    // One cell wide (the Tile tool): it takes coordinates joining the wall's again.
    texturePainter.setSingleTileIndex(2, 3, 0);
    REQUIRE(cliffIndexAt(terrain, 2, 3) != 0);
    CHECK(cliffInfoAt(terrain, 2, 3).uv.at(2) == cliffInfoAt(stretched, 3, 3).uv.at(0));
    CHECK(cliffInfoAt(terrain, 2, 3).uv.at(4) == cliffInfoAt(stretched, 3, 3).uv.at(6));
    // Of another class: the stretched cells are TestA's, a TestB cell does not join them.
    texturePainter.setSingleTileIndex(2, 4, 1);
    CHECK(cliffIndexAt(terrain, 2, 4) == 0);
}

TEST_CASE("Cliff texture: the tool and the command are one undo step; undone, the bytes are the same") {
    auto document = documentOf(walledTerrain(40, 40, 20, 48));
    const auto asRead = document.terrain();
    const auto blendBytes = TerrainEncoder().encodeBlendTileData(asRead);
    const TextureEditor textureEditor;
    TextureToolState textureToolState;
    TexturePalette texturePalette;
    const auto outcome =
        textureEditor.run(TextureEdit{AdjustCliffTexture{195, 155}}, document, textureToolState, texturePalette);
    CHECK(outcome.done);
    CHECK(outcome.note.find("Cliff texture: 117 cells with stretched texture coordinates") == 0);
    CHECK(document.undoCount() == 1);
    CHECK(document.texturesEdited());  // saved with the tables optimized
    CHECK(cliffIndexAt(document.terrain(), 19, 15) != 0);
    CHECK(document.terrain().heights == asRead.heights);
    CHECK(document.terrain().cellCliffState == asRead.cellCliffState);  // the passability is not the texture's
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(TerrainEncoder().encodeBlendTileData(document.terrain()) == blendBytes);

    // Flat ground: nothing changes, no step. Off the map: refused.
    const auto flatOutcome =
        textureEditor.run(TextureEdit{AdjustCliffTexture{55, 55}}, document, textureToolState, texturePalette);
    CHECK_FALSE(flatOutcome.done);
    CHECK_FALSE(flatOutcome.error);
    CHECK(
        textureEditor.run(TextureEdit{AdjustCliffTexture{-50, 55}}, document, textureToolState, texturePalette).error);
    CHECK(document.undoCount() == 0);

    // The tool: a click on the wall.
    MapEditor mapEditor(MapEditor::Game{});
    mapEditor.open(&document, {"team"}, "team", {});
    CHECK(mapEditor.run(commands::Edit{TextureEdit{UseTextureTool{TextureTool::cliffTexture}}}));
    CHECK(mapEditor.state().tool == "cliff_texture");
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{195, 155}, {}, {}}}));
    CHECK_FALSE(mapEditor.run(commands::Edit{commands::Release{}}));
    CHECK(document.undoCount() == 1);
    CHECK(mapEditor.state().note.find("Cliff texture: ") == 0);
    CHECK(mapEditor.run(commands::Edit{commands::Undo{}}));
    CHECK(document.terrain() == asRead);
}
