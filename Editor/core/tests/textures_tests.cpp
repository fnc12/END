// The texture tools (textures/, END-TERRAIN-EDITOR-DESIGN.md T3): the commands read once
// (TextureCommandParser), WorldBuilder's rules on fixture terrains (TexturePainter: each blend shape, the
// long diagonal, 3-way blends, the reuse of identical records, autoBlendOut's growth over a nearly surrounded
// cell; TextureFiller; TileOptimizer), the engine's limits refused, a paint command and a paint stroke one
// undo step each with the bytes back after the undo, and the map saved optimized; the map's use of the limits
// (TextureUsageMeter) as the palette and the agent read it.
#include "commands.h"
#include "map_document.h"
#include "map_editor.h"
#include "terrain/terrain_encoder.h"
#include "textures/paint_brush.h"
#include "textures/texture_atlas_fit.h"
#include "textures/texture_class_allocator.h"
#include "textures/texture_editor.h"
#include "textures/texture_filler.h"
#include "textures/texture_limits.h"
#include "textures/texture_painter.h"
#include "textures/texture_usage_meter.h"
#include "textures/texture_usage_publisher.h"
#include "textures/tile_optimizer.h"
#include "agent/readers/store_catalog_reader.h"
#include "storage.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

using namespace end_editor;

namespace {
    // `width` x `height` cells, no border, every cell the texture class TestA (classes TestA, TestB, TestC of
    // 2 x 2 tiles: tiles 0.., 4.., 8..), no blends.
    MapTerrain texturedTerrain(std::int32_t width, std::int32_t height) {
        MapTerrain terrain;
        terrain.heightMapVersion = 4;
        terrain.blendTileVersion = 8;
        terrain.width = width;
        terrain.height = height;
        terrain.boundaries = {TerrainBoundary{width - 1, height - 1}};
        const auto cells = std::size_t(width) * std::size_t(height);
        terrain.heights.assign(cells, 16);
        terrain.tileIndexes.assign(cells, 0);
        terrain.blendTileIndexes.assign(cells, 0);
        terrain.extraBlendTileIndexes.assign(cells, 0);
        terrain.cliffInfoIndexes.assign(cells, 0);
        terrain.cellCliffState.assign(std::size_t((width + 7) / 8 * height), 0);
        terrain.bitmapTileCount = 12;
        terrain.textureClasses = {MapTextureClass{0, 4, 2, 0, "TestA"},
                                  MapTextureClass{4, 4, 2, 0, "TestB"},
                                  MapTextureClass{8, 4, 2, 0, "TestC"}};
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

    TexturePalette palette() {
        TexturePalette texturePalette;
        texturePalette.globalTextureClasses = {GlobalTextureClass{"TestA", 4, 2, false},
                                               GlobalTextureClass{"TestB", 4, 2, false},
                                               GlobalTextureClass{"TestC", 4, 2, false},
                                               GlobalTextureClass{"TestD", 9, 3, false},
                                               GlobalTextureClass{"TestEdge", 4, 2, true}};
        return texturePalette;
    }

    // Paints a rectangle of cells (x0 <= x < x1, y0 <= y < y1) with a class, nothing blended.
    void fillCells(MapTerrain& terrain, std::int32_t textureClass, int x0, int y0, int x1, int y1) {
        TexturePainter texturePainter(terrain, true);
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                texturePainter.setTileIndex(x, y, textureClass);
            }
        }
    }

    std::size_t cellOf(const MapTerrain& terrain, int x, int y) {
        return std::size_t(y) * std::size_t(terrain.width) + std::size_t(x);
    }

    const MapBlendTile& blendAt(const MapTerrain& terrain, int x, int y) {
        return terrain.blendTiles.at(std::size_t(terrain.blendTileIndexes.at(cellOf(terrain, x, y))));
    }

    // What a cell looks like, by names: its base class and the tile's place in it; each blend's class, place
    // and shape.
    using CellLook = std::tuple<std::string, int, std::string, int, int, int, int, int, int, int, std::string, int>;

    std::vector<CellLook> looks(MapTerrain terrain) {
        TexturePainter texturePainter(terrain, true);
        const auto place = [&](int tileIndex, std::string& name) {
            const auto textureClass = texturePainter.textureClassOfTile(tileIndex);
            if (textureClass < 0) {
                name = "?";
                return tileIndex;
            }
            const auto& mapTextureClass = terrain.textureClasses.at(std::size_t(textureClass));
            name = mapTextureClass.name;
            return tileIndex - mapTextureClass.firstTile * 4;
        };
        std::vector<CellLook> result;
        for (std::size_t cell = 0; cell < terrain.tileIndexes.size(); ++cell) {
            CellLook cellLook{};
            std::get<1>(cellLook) = place(terrain.tileIndexes.at(cell), std::get<0>(cellLook));
            if (const auto blend = terrain.blendTileIndexes.at(cell); blend != 0) {
                const auto& mapBlendTile = terrain.blendTiles.at(std::size_t(blend));
                std::get<3>(cellLook) = place(mapBlendTile.tile, std::get<2>(cellLook));
                std::get<4>(cellLook) = mapBlendTile.horizontal;
                std::get<5>(cellLook) = mapBlendTile.vertical;
                std::get<6>(cellLook) = mapBlendTile.rightDiagonal;
                std::get<7>(cellLook) = mapBlendTile.leftDiagonal;
                std::get<8>(cellLook) = mapBlendTile.inverted & invertedMask;
                std::get<9>(cellLook) = mapBlendTile.longDiagonal;
            }
            if (const auto extra = terrain.extraBlendTileIndexes.at(cell); extra != 0) {
                std::get<11>(cellLook) = place(terrain.blendTiles.at(std::size_t(extra)).tile, std::get<10>(cellLook));
            }
            result.push_back(cellLook);
        }
        return result;
    }

    TextureEdit parsedTexture(const std::string& text) {
        auto parsed = commands::parse(text);
        INFO(text);
        REQUIRE(std::holds_alternative<commands::Command>(parsed));
        auto& command = std::get<commands::Command>(parsed);
        REQUIRE(std::holds_alternative<commands::Edit>(command));
        auto& edit = std::get<commands::Edit>(command);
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

    MapDocument documentOf(const MapTerrain& terrain) {
        MapFile mapFile;
        mapFile.terrain = terrain;
        return MapDocument(std::move(mapFile));
    }
}

TEST_CASE("Texture commands: read once, checked before anything runs") {
    CHECK(parsedTexture("terrain.tool\tpaint") == TextureEdit{UseTextureTool{TextureTool::paint}});
    CHECK(parsedTexture("terrain.tool\tfill") == TextureEdit{UseTextureTool{TextureTool::fill}});
    CHECK(parsedTexture("terrain.tool\teyedropper") == TextureEdit{UseTextureTool{TextureTool::eyedropper}});
    CHECK(parsedTexture("terrain.tool\tblend") == TextureEdit{UseTextureTool{TextureTool::blend}});
    CHECK(parsedTexture("terrain.texture\tGrassType1") == TextureEdit{SetTexture{"GrassType1"}});
    CHECK(parsedTexture("terrain.paint\tdisc:100,200,50\tGrassType1") ==
          TextureEdit{PaintTexture{ShapeDisc{100, 200, 50}, "GrassType1", true}});
    CHECK(parsedTexture("terrain.paint\trect:0,0,100,50\tSand\tnone") ==
          TextureEdit{PaintTexture{ShapeRectangle{0, 0, 100, 50}, "Sand", false}});
    CHECK(parsedTexture("terrain.paint\tpath:40;0,0;100,100\tSand\tauto") ==
          TextureEdit{PaintTexture{ShapePath{40, {PolygonPoint{0, 0}, PolygonPoint{100, 100}}}, "Sand", true}});
    CHECK(parsedTexture("terrain.fill\t10,20\tSand") == TextureEdit{FillTexture{10, 20, "Sand", false}});
    CHECK(parsedTexture("terrain.fill\t10,20\tSand\treplace") == TextureEdit{FillTexture{10, 20, "Sand", true}});
    CHECK(parsedTexture("terrain.blend\t10,20") == TextureEdit{BlendTextureEdges{10, 20}});

    CHECK(refusal("terrain.texture") == "error:missing_argument");
    CHECK(refusal("terrain.paint\tdisc:1,2,3") == "error:missing_argument");
    CHECK(refusal("terrain.paint\toval:1,2\tSand") == "error:bad_argument");
    CHECK(refusal("terrain.paint\tdisc:1,2,3\tSand\tsoft") == "error:bad_argument");
    CHECK(refusal("terrain.fill\t10\tSand") == "error:bad_argument");
    CHECK(refusal("terrain.fill\t10,20\tSand\tall") == "error:bad_argument");
    CHECK(refusal("terrain.blend\tx,y") == "error:bad_argument");
    // The tools and the texture need no map; the commands do.
    CHECK_FALSE(commands::needsMap(commands::Edit{TextureEdit{UseTextureTool{TextureTool::fill}}}));
    CHECK_FALSE(commands::needsMap(commands::Edit{TextureEdit{SetTexture{"Sand"}}}));
    CHECK(commands::needsMap(commands::Edit{TextureEdit{BlendTextureEdges{1, 2}}}));
}

TEST_CASE("Texture classes: getTileNdxForClass, getTextureClass, setTileNdx") {
    auto terrain = texturedTerrain(8, 8);
    TexturePainter texturePainter(terrain, true);
    // TestB (tiles 4..7, 2 x 2): cell (3, 3) is tile 4 + 1 + 2 = 7, its north-east quarter.
    CHECK(texturePainter.tileIndexForClass(3, 3, 1) == (7 << 2 | 2 | 1));
    CHECK(texturePainter.tileIndexForClass(4, 0, 1) == (4 << 2));
    CHECK(texturePainter.tileIndexForClass(2, 4, 2) == (9 << 2));
    texturePainter.setTileIndex(3, 3, 1);
    CHECK(texturePainter.textureClass(3, 3, true) == 1);
    CHECK(texturePainter.textureClass(2, 3, true) == 0);
    CHECK(texturePainter.textureClass(-1, 3, true) == -1);
    terrain.blendTileIndexes.at(cellOf(terrain, 3, 3)) = 1;
    CHECK(texturePainter.textureClass(3, 3, false) == -1);  // blended
    CHECK(texturePainter.textureClass(3, 3, true) == 1);
    CHECK(texturePainter.textureClassOfTile(400) == -1);

    // A second class of the same name stands for the first (WorldBuilder's one global class per name).
    terrain.textureClasses.push_back(MapTextureClass{12, 4, 2, 0, "TestB"});
    terrain.bitmapTileCount = 16;
    texturePainter.refreshClasses();
    CHECK(texturePainter.textureClassOfTile(13 << 2) == 1);
}

TEST_CASE("Blend shapes: horizontal, vertical, diagonal and the long diagonal, identical records reused") {
    auto terrain = texturedTerrain(10, 10);
    TexturePainter texturePainter(terrain, true);
    const auto current = [&](int x, int y) {
        return std::int32_t(terrain.tileIndexes.at(cellOf(terrain, x, y)));
    };
    const auto blendTile = [&](int x, int y) {
        return texturePainter.tileIndexForClass(x, y, 1);
    };
    // From the left: horizontal, inverted (opaque at the left).
    texturePainter.blendSpecificTiles(3, 3, 2, 3, current(3, 3), blendTile(3, 3), false);
    CHECK(terrain.blendTileIndexes.at(cellOf(terrain, 3, 3)) == 1);
    CHECK(blendAt(terrain, 3, 3) == MapBlendTile{blendTile(3, 3), 1, 0, 0, 0, 1, 0, -1});
    // From the right: not inverted.
    texturePainter.blendSpecificTiles(3, 5, 4, 5, current(3, 5), blendTile(3, 5), false);
    CHECK(blendAt(terrain, 3, 5) == MapBlendTile{blendTile(3, 5), 1, 0, 0, 0, 0, 0, -1});
    // From the south: vertical, inverted; from the north: not.
    texturePainter.blendSpecificTiles(5, 3, 5, 2, current(5, 3), blendTile(5, 3), false);
    CHECK(blendAt(terrain, 5, 3) == MapBlendTile{blendTile(5, 3), 0, 1, 0, 0, 1, 0, -1});
    texturePainter.blendSpecificTiles(5, 5, 5, 6, current(5, 5), blendTile(5, 5), false);
    CHECK(blendAt(terrain, 5, 5) == MapBlendTile{blendTile(5, 5), 0, 1, 0, 0, 0, 0, -1});
    // From the north-east: the right diagonal; from the south-west: the left one, inverted.
    texturePainter.blendSpecificTiles(7, 3, 8, 4, current(7, 3), blendTile(7, 3), false);
    CHECK(blendAt(terrain, 7, 3) == MapBlendTile{blendTile(7, 3), 0, 0, 1, 0, 0, 0, -1});
    texturePainter.blendSpecificTiles(7, 5, 6, 4, current(7, 5), blendTile(7, 5), false);
    CHECK(blendAt(terrain, 7, 5) == MapBlendTile{blendTile(7, 5), 0, 0, 0, 1, 1, 0, -1});
    // The long diagonal flips the diagonal and the inversion.
    texturePainter.blendSpecificTiles(1, 7, 0, 6, current(1, 7), blendTile(1, 7), true);
    CHECK(blendAt(terrain, 1, 7) == MapBlendTile{blendTile(1, 7), 0, 0, 1, 0, 0, 1, -1});
    CHECK(terrain.blendTiles.size() == 8);
    // A cell of the same tile and the same shape reuses the record (findOrCreateBlendTile).
    texturePainter.blendSpecificTiles(7, 7, 6, 7, current(7, 7), blendTile(7, 7), false);
    CHECK(blendTile(7, 7) == blendTile(3, 3));
    CHECK(terrain.blendTileIndexes.at(cellOf(terrain, 7, 7)) == 1);
    CHECK(terrain.blendTiles.size() == 8);
    // A source that continues the cell's own texture: no blend (blendTile).
    terrain.blendTileIndexes.at(cellOf(terrain, 1, 1)) = 3;
    texturePainter.blendTile(1, 1, 0, 1);
    CHECK(terrain.blendTileIndexes.at(cellOf(terrain, 1, 1)) == 0);
}

TEST_CASE("autoBlendOut: the cells around a region blended towards it, from a side or a corner") {
    auto terrain = texturedTerrain(9, 9);
    fillCells(terrain, 1, 3, 3, 6, 6);  // a 3 x 3 block of TestB
    TexturePainter texturePainter(terrain, true);
    std::vector<std::uint8_t> region(81, 0);
    texturePainter.autoBlendOut(4, 4, region);
    int blended = 0;
    for (int y = 0; y < 9; ++y) {
        for (int x = 0; x < 9; ++x) {
            const bool ring = x >= 2 && x <= 6 && y >= 2 && y <= 6 && !(x >= 3 && x <= 5 && y >= 3 && y <= 5);
            INFO("cell " << x << ", " << y);
            CHECK((terrain.blendTileIndexes.at(cellOf(terrain, x, y)) != 0) == ring);
            CHECK(region.at(cellOf(terrain, x, y)) == (x >= 3 && x <= 5 && y >= 3 && y <= 5 ? 1 : 0));
            blended += ring;
        }
    }
    CHECK(blended == 16);
    // A side: from the block's cell next to it; a corner: from the block's corner cell.
    CHECK(blendAt(terrain, 2, 4).horizontal == 1);
    CHECK(blendAt(terrain, 2, 4).inverted == 0);  // the block is to its east
    CHECK(blendAt(terrain, 4, 6).vertical == 1);
    CHECK(blendAt(terrain, 4, 6).inverted == 1);  // the block is to its south
    CHECK(blendAt(terrain, 2, 2).rightDiagonal == 1);
    CHECK(blendAt(terrain, 6, 6).leftDiagonal == 1);
    CHECK(blendAt(terrain, 6, 6).inverted == 1);
    for (const auto& [x, y]: {std::pair{2, 4}, std::pair{4, 6}, std::pair{2, 2}}) {
        CHECK(texturePainter.textureClassOfTile(blendAt(terrain, x, y).tile) == 1);
    }
    // Once more: everything is blended already, nothing changes.
    const auto once = terrain;
    texturePainter.autoBlendOut(4, 4, region);
    CHECK(terrain == once);
    // A blended cell starts nothing.
    texturePainter.autoBlendOut(2, 4, region);
    CHECK(terrain == once);
}

TEST_CASE("autoBlendOut: a cell with the region on two sides gets a long diagonal; one nearly surrounded joins it") {
    auto terrain = texturedTerrain(9, 9);
    // TestB at (3, 3), (4, 3), (3, 4): the cell (4, 4) has it to its west and south.
    fillCells(terrain, 1, 3, 3, 5, 4);
    fillCells(terrain, 1, 3, 4, 4, 5);
    TexturePainter texturePainter(terrain, true);
    std::vector<std::uint8_t> region;
    texturePainter.autoBlendOut(3, 3, region);
    CHECK(texturePainter.textureClass(4, 4, true) == 0);
    // WorldBuilder's "corner funny blend": the source is beyond the corner, the diagonal flipped long.
    CHECK(blendAt(terrain, 4, 4) == MapBlendTile{texturePainter.tileIndexForClass(4, 4, 1), 0, 0, 0, 1, 1, 1, -1});

    // TestB around (4, 4) on three sides: the cell becomes TestB, unblended.
    auto surrounded = texturedTerrain(9, 9);
    fillCells(surrounded, 1, 3, 3, 6, 4);
    fillCells(surrounded, 1, 3, 4, 4, 6);
    fillCells(surrounded, 1, 5, 4, 6, 6);
    TexturePainter surroundedPainter(surrounded, true);
    surroundedPainter.autoBlendOut(3, 3, region);
    CHECK(surroundedPainter.textureClass(4, 4, false) == 1);
    CHECK(surrounded.tileIndexes.at(cellOf(surrounded, 4, 4)) == surroundedPainter.tileIndexForClass(4, 4, 1));
}

TEST_CASE("3-way blends: a second blend over a blended cell goes into the extra layer") {
    // TestB in columns 0..2, TestA in column 3, TestC in columns 4..6.
    auto terrain = texturedTerrain(7, 5);
    fillCells(terrain, 1, 0, 0, 3, 5);
    fillCells(terrain, 2, 4, 0, 7, 5);
    auto without3Way = terrain;
    TexturePainter texturePainter(terrain, true);
    std::vector<std::uint8_t> region;
    texturePainter.autoBlendOut(0, 0, region);
    texturePainter.autoBlendOut(6, 0, region);
    for (int y = 0; y < 5; ++y) {
        INFO("row " << y);
        const auto cell = cellOf(terrain, 3, y);
        REQUIRE(terrain.blendTileIndexes.at(cell) != 0);
        REQUIRE(terrain.extraBlendTileIndexes.at(cell) != 0);
        CHECK(texturePainter.textureClassOfTile(blendAt(terrain, 3, y).tile) == 1);
        CHECK(texturePainter.textureClassOfTile(
                  terrain.blendTiles.at(std::size_t(terrain.extraBlendTileIndexes.at(cell))).tile) == 2);
        // The base is horizontal, not flipped; the extra one is horizontal from the east.
        CHECK(terrain.blendTiles.at(std::size_t(terrain.extraBlendTileIndexes.at(cell))).inverted == 0);
    }
    // Without Use3WayTerrainBlends the second blend replaces the first.
    TexturePainter twoWay(without3Way, false);
    twoWay.autoBlendOut(0, 0, region);
    twoWay.autoBlendOut(6, 0, region);
    for (int y = 0; y < 5; ++y) {
        const auto cell = cellOf(without3Way, 3, y);
        CHECK(without3Way.extraBlendTileIndexes.at(cell) == 0);
        CHECK(twoWay.textureClassOfTile(blendAt(without3Way, 3, y).tile) == 2);
    }
}

TEST_CASE("Texture limits: tiles, classes, the terrain texture's space and the blend tiles") {
    const TextureClassAllocator textureClassAllocator;
    auto terrain = texturedTerrain(4, 4);
    const GlobalTextureClass nine{"TestD", 9, 3, false};
    CHECK_FALSE(textureClassAllocator.check(terrain, nine));
    CHECK_FALSE(textureClassAllocator.check(terrain, GlobalTextureClass{"TestB", 4, 2, false}));  // has it
    terrain.bitmapTileCount = 1020;
    CHECK(textureClassAllocator.check(terrain, nine) == TextureLimit::sourceTiles);
    std::optional<TextureLimit> textureLimit;
    const auto before = terrain;
    CHECK_FALSE(textureClassAllocator.allocate(terrain, nine, textureLimit));
    CHECK(textureLimit == TextureLimit::sourceTiles);
    CHECK(terrain == before);

    auto many = texturedTerrain(4, 4);
    many.textureClasses.clear();
    for (int index = 0; index < numTextureClasses; ++index) {
        many.textureClasses.push_back(MapTextureClass{index, 1, 1, 0, "Class" + std::to_string(index)});
    }
    many.bitmapTileCount = numTextureClasses;
    CHECK(textureClassAllocator.check(many, GlobalTextureClass{"One", 1, 1, false}) == TextureLimit::textureClasses);

    // Nine classes of 10 x 10 fill 30 x 30 of the 31 x 31 grid: a tenth has no place.
    auto large = texturedTerrain(4, 4);
    large.textureClasses.clear();
    large.bitmapTileCount = 0;
    for (int index = 0; index < 9; ++index) {
        large.textureClasses.push_back(
            MapTextureClass{large.bitmapTileCount, 100, 10, 0, "Large" + std::to_string(index)});
        large.bitmapTileCount += 100;
    }
    CHECK(TextureAtlasFit().fits(large.textureClasses));
    CHECK_FALSE(textureClassAllocator.check(large, GlobalTextureClass{"Small", 1, 1, false}));
    large.bitmapTileCount = 900;
    CHECK(textureClassAllocator.check(large, GlobalTextureClass{"Large9", 100, 10, false}) == TextureLimit::atlasSpace);

    // The blend tiles: a full table takes no new record.
    auto full = texturedTerrain(6, 6);
    full.blendTiles.resize(std::size_t(numBlendTiles));
    for (std::size_t index = 1; index < full.blendTiles.size(); ++index) {
        full.blendTiles.at(index).tile = 0;
        full.blendTiles.at(index).customEdgeClass = std::int32_t(index);  // all different, used by no cell
    }
    TexturePainter texturePainter(full, true);
    CHECK(texturePainter.findOrCreateBlendTile(MapBlendTile{4 << 2, 1, 0, 0, 0, 0, 0, -1}) == -1);
    CHECK(texturePainter.blendTilesFull());
    // The paint command optimizes the tables (none of those records is used) and paints.
    auto document = documentOf(full);
    TextureToolState textureToolState;
    const auto textureOutcome =
        TextureEditor().run(TextureEdit{PaintTexture{ShapeRectangle{10, 10, 30, 30}, "TestB", true}},
                            document,
                            textureToolState,
                            palette());
    CHECK(textureOutcome.done);
    CHECK(document.terrain().blendTiles.size() < 100);
    // A class that would pass the source tiles is refused with a note, nothing changed.
    auto nearlyFull = texturedTerrain(6, 6);
    nearlyFull.bitmapTileCount = 1020;
    auto refusedDocument = documentOf(nearlyFull);
    const auto refused = TextureEditor().run(TextureEdit{PaintTexture{ShapeDisc{20, 20, 10}, "TestD", true}},
                                             refusedDocument,
                                             textureToolState,
                                             palette());
    CHECK(refused.error);
    CHECK(refused.note.find("NUM_SOURCE_TILES") != std::string::npos);
    CHECK(refusedDocument.undoCount() == 0);
    CHECK(refusedDocument.terrain() == nearlyFull);
    // A BlendEdges texture is not painted; a name the palette lacks neither.
    CHECK(TextureEditor()
              .run(TextureEdit{PaintTexture{ShapeDisc{20, 20, 10}, "TestEdge", true}},
                   refusedDocument,
                   textureToolState,
                   palette())
              .error);
    CHECK(TextureEditor()
              .run(TextureEdit{PaintTexture{ShapeDisc{20, 20, 10}, "Nothing", true}},
                   refusedDocument,
                   textureToolState,
                   palette())
              .error);
}

TEST_CASE("Texture usage: the fit check's own numbers, the closest limit, the textures that would not fit") {
    const TextureUsageMeter textureUsageMeter;
    // Nine classes of 10 x 10 and one of 1 x 1: 901 of the 31 x 31 slots, each 264 x 264 pixels.
    auto large = texturedTerrain(4, 4);
    large.textureClasses.clear();
    large.bitmapTileCount = 0;
    for (int index = 0; index < 9; ++index) {
        large.textureClasses.push_back(
            MapTextureClass{large.bitmapTileCount, 100, 10, 0, "Large" + std::to_string(index)});
        large.bitmapTileCount += 100;
    }
    large.textureClasses.push_back(MapTextureClass{large.bitmapTileCount, 1, 1, 0, "Small"});
    large.bitmapTileCount += 1;
    const auto textureUsage = textureUsageMeter.measure(large);
    const auto textureAtlasPlacement = TextureAtlasFit().place(large.textureClasses);
    CHECK(textureAtlasPlacement.fits);
    CHECK(textureAtlasPlacement.placedSlots == 901);
    CHECK(textureUsage.atlasSlots == textureAtlasPlacement.placedSlots);
    CHECK(textureUsage.atlasFits == TextureAtlasFit().fits(large.textureClasses));
    CHECK(textureUsage.atlasArea == std::int64_t(901) * 264 * 264);
    CHECK(textureUsage.sourceTiles == 901);
    CHECK(textureUsage.textureClasses == 10);
    CHECK(textureUsage.blendTiles == std::int32_t(large.blendTiles.size()));
    // 901 * 264^2 / 8192^2: 93 % of the texture's area (rounded down); the tiles 87 % of 1024.
    CHECK(textureUsageMeter.percent(textureUsage, TextureLimit::atlasSpace) == 93);
    CHECK(textureUsageMeter.percent(textureUsage, TextureLimit::sourceTiles) == 87);
    CHECK(textureUsageMeter.closestLimit(textureUsage) == TextureLimit::atlasSpace);
    CHECK(textureUsageMeter.name(TextureLimit::atlasSpace) == "atlas_space");
    // The refusal is the same comparison: a tenth 10 x 10 class has no place, a 1 x 1 one still does.
    const GlobalTextureClass tenth{"Large9", 100, 10, false};
    const GlobalTextureClass one{"One", 1, 1, false};
    CHECK(TextureClassAllocator().check(large, tenth) ==
          textureUsageMeter.passedLimit(textureUsageMeter.measureWith(large, tenth)));
    CHECK(TextureClassAllocator().check(large, tenth) == TextureLimit::atlasSpace);
    CHECK_FALSE(TextureClassAllocator().check(large, one));
    CHECK(textureUsageMeter.measureWith(large, one).atlasSlots == 902);
    // Many classes of one tile: the classes are the closest limit.
    auto many = texturedTerrain(4, 4);
    many.textureClasses.clear();
    for (int index = 0; index < 250; ++index) {
        many.textureClasses.push_back(MapTextureClass{index, 1, 1, 0, "Class" + std::to_string(index)});
    }
    many.bitmapTileCount = 250;
    CHECK(textureUsageMeter.closestLimit(textureUsageMeter.measure(many)) == TextureLimit::textureClasses);

    // The store: map_texture_usage and map_texture_refusals, read back by the agent's GET /terrain/textures.
    auto storage = makeStorage(":memory:");
    storage.sync_schema();
    TexturePalette texturePalette;
    texturePalette.globalTextureClasses = {GlobalTextureClass{"Large0", 100, 10, false}, one, tenth};
    for (const auto& globalTextureClass: texturePalette.globalTextureClasses) {
        TerrainTextureRow terrainTextureRow;
        terrainTextureRow.name = globalTextureClass.name;
        terrainTextureRow.available = true;
        storage.insert(terrainTextureRow);
    }
    TextureUsagePublisher().publish(storage, large, texturePalette, 7);
    const auto mapTextureUsageRow = storage.get<MapTextureUsageRow>(1);
    CHECK(mapTextureUsageRow.atlasPercent == 93);
    CHECK(mapTextureUsageRow.atlasSlots == 901);
    CHECK(mapTextureUsageRow.atlasAreaTotal == std::int64_t(8192) * 8192);
    CHECK(mapTextureUsageRow.closestLimit == "atlas_space");
    CHECK(mapTextureUsageRow.closestPercent == 93);
    CHECK(mapTextureUsageRow.revision == 7);
    CHECK(mapTextureUsageRow.closestNote.empty());  // the terrain texture is the nearest
    const auto mapTextureRefusalRows = storage.get_all<MapTextureRefusalRow>();
    REQUIRE(mapTextureRefusalRows.size() == 1);
    CHECK(mapTextureRefusalRows.at(0).name == "Large9");
    CHECK(mapTextureRefusalRows.at(0).note.find("no free place for its 10 x 10 tiles") != std::string::npos);
    CHECK(TextureUsagePublisher().closestNote(textureUsageMeter.measure(many)).find("250 of 256") != std::string::npos);
    const agent::StoreCatalogReader storeCatalogReader(storage);
    const auto terrainTextures = storeCatalogReader.terrainTextures("");
    REQUIRE(terrainTextures.size() == 3);
    CHECK(terrainTextures.at(0).fits);  // the map has it
    CHECK(terrainTextures.at(1).fits);
    CHECK_FALSE(terrainTextures.at(2).fits);
    CHECK(terrainTextures.at(2).refusedBy == "atlas_space");
    const auto terrainTextureUsage = storeCatalogReader.terrainTextureUsage();
    REQUIRE(terrainTextureUsage);
    CHECK(terrainTextureUsage->atlasPercent == 93);
    CHECK(terrainTextureUsage->sourceTiles == 901);
    TextureUsagePublisher().clear(storage);
    CHECK_FALSE(storeCatalogReader.terrainTextureUsage());
    CHECK(storeCatalogReader.terrainTextures("").at(2).fits);
}

TEST_CASE("optimizeTiles: classes in order of first use, unused and identical blend tiles gone, the look kept") {
    auto terrain = texturedTerrain(12, 10);
    // An unused class first, TestB painted and blended, then records nobody uses and a duplicate.
    for (auto& tileIndex: terrain.tileIndexes) {
        tileIndex = std::int16_t(tileIndex + (4 << 2));
    }
    for (auto& textureClass: terrain.textureClasses) {
        textureClass.firstTile += 4;
    }
    terrain.textureClasses.insert(terrain.textureClasses.begin(), MapTextureClass{0, 4, 2, 7, "TestUnused"});
    terrain.bitmapTileCount = 16;
    fillCells(terrain, 2, 6, 0, 12, 10);  // TestB, the east half
    TexturePainter texturePainter(terrain, true);
    std::vector<std::uint8_t> region;
    texturePainter.autoBlendOut(8, 5, region);
    const auto usedRecords = terrain.blendTiles.size() - 1;
    terrain.blendTiles.push_back(MapBlendTile{4 << 2, 0, 1, 0, 0, 0, 0, -1});  // unused
    terrain.blendTiles.push_back(terrain.blendTiles.at(1));  // a duplicate of record 1, on a cell of record 1
    const auto usingFirst = std::find(terrain.blendTileIndexes.begin(), terrain.blendTileIndexes.end(), 1);
    REQUIRE(usingFirst != terrain.blendTileIndexes.end());
    *usingFirst = std::int16_t(terrain.blendTiles.size() - 1);
    // A forced flip without a 3-way blend over it.
    terrain.blendTiles.at(std::size_t(terrain.blendTileIndexes.at(cellOf(terrain, 5, 4)))).inverted |= flippedMask;
    const auto looksBefore = looks(terrain);

    auto optimized = terrain;
    REQUIRE(TileOptimizer().optimize(optimized, palette().globalTextureClasses));
    // Column by column from (0, 0): TestA first, then TestB.
    REQUIRE(optimized.textureClasses.size() == 2);
    CHECK(optimized.textureClasses.at(0) == MapTextureClass{0, 4, 2, 0, "TestA"});
    CHECK(optimized.textureClasses.at(1) == MapTextureClass{4, 4, 2, 0, "TestB"});
    CHECK(optimized.bitmapTileCount == 8);
    CHECK(optimized.blendTiles.size() - 1 <= usedRecords);
    for (std::size_t index = 1; index < optimized.blendTiles.size(); ++index) {
        CHECK((optimized.blendTiles.at(index).inverted & flippedMask) == 0);
    }
    auto looksAfter = looks(optimized);
    CHECK(looksAfter == looksBefore);
    // Optimized again: the same.
    auto twice = optimized;
    REQUIRE(TileOptimizer().optimize(twice, palette().globalTextureClasses));
    CHECK(twice == optimized);
}

TEST_CASE("Fill: WorldBuilder's flood fill keeps the region's blends and turns those of the old class") {
    auto terrain = texturedTerrain(9, 9);
    fillCells(terrain, 1, 3, 3, 6, 6);
    TexturePainter texturePainter(terrain, true);
    std::vector<std::uint8_t> region;
    texturePainter.autoBlendOut(4, 4, region);
    // The block (TestB) filled with TestC: the ring's blends become TestC's.
    std::optional<TextureLimit> textureLimit;
    auto filled = terrain;
    CHECK(TextureFiller().fill(filled, 4, 4, GlobalTextureClass{"TestC", 4, 2, false}, false, true, {}, textureLimit) ==
          TextureFillResult::filled);
    TexturePainter filledPainter(filled, true);
    for (int y = 3; y < 6; ++y) {
        for (int x = 3; x < 6; ++x) {
            CHECK(filledPainter.textureClass(x, y, false) == 2);
        }
    }
    CHECK(filledPainter.textureClassOfTile(blendAt(filled, 2, 4).tile) == 2);
    CHECK(filledPainter.textureClassOfTile(blendAt(filled, 2, 2).tile) == 2);
    CHECK(blendAt(filled, 2, 4).horizontal == 1);
    CHECK(filledPainter.textureClass(0, 0, true) == 0);
    // The same texture again: nothing.
    CHECK(TextureFiller().fill(filled, 4, 4, GlobalTextureClass{"TestC", 4, 2, false}, false, true, {}, textureLimit) ==
          TextureFillResult::sameTexture);
    // Replace: every TestA cell of the map, the blends kept.
    auto replaced = terrain;
    CHECK(
        TextureFiller().fill(replaced, 0, 0, GlobalTextureClass{"TestC", 4, 2, false}, true, true, {}, textureLimit) ==
        TextureFillResult::filled);
    TexturePainter replacedPainter(replaced, true);
    CHECK(replacedPainter.textureClass(8, 8, true) == 2);
    CHECK(replacedPainter.textureClass(2, 4, true) == 2);
    CHECK(replaced.blendTileIndexes.at(cellOf(replaced, 2, 4)) == terrain.blendTileIndexes.at(cellOf(terrain, 2, 4)));
    CHECK(replacedPainter.textureClass(4, 4, true) == 1);
    // Replace with a class the map lacks, of no more tiles: the class itself is swapped, then optimized.
    auto swapped = terrain;
    CHECK(TextureFiller().fill(swapped,
                               0,
                               0,
                               GlobalTextureClass{"TestE", 1, 1, false},
                               true,
                               true,
                               palette().globalTextureClasses,
                               textureLimit) == TextureFillResult::filled);
    CHECK(TextureClassAllocator().find(swapped, "TestA") < 0);
    CHECK(TextureClassAllocator().find(swapped, "TestE") >= 0);
    // ... of more tiles: WorldBuilder does nothing.
    CHECK(TextureFiller().fill(swapped,
                               0,
                               0,
                               GlobalTextureClass{"TestD", 9, 3, false},
                               true,
                               true,
                               palette().globalTextureClasses,
                               textureLimit) == TextureFillResult::swapTooLarge);
}

TEST_CASE("A painted cell drops its index repairs; the paint brush covers WorldBuilder's square or a round") {
    auto terrain = texturedTerrain(6, 6);
    terrain.repairedIndexes = {TerrainIndexRepair{TerrainCellLayer::blendTile, 7, 99},
                               TerrainIndexRepair{TerrainCellLayer::cliffInfo, 7, 98},
                               TerrainIndexRepair{TerrainCellLayer::extraBlendTile, 8, 97}};
    TexturePainter texturePainter(terrain, true);
    texturePainter.setTileIndex(1, 1, 1);  // cell 7
    CHECK(terrain.repairedIndexes == std::vector<TerrainIndexRepair>{{TerrainCellLayer::extraBlendTile, 8, 97}});

    const PaintBrush paintBrush;
    const auto cells = [&](BrushShape brushShape, int width) {
        std::vector<std::pair<int, int>> visited;
        const auto big = texturedTerrain(12, 12);
        paintBrush.forEachCell(big, brushShape, width, 5, 5, [&](std::int32_t x, std::int32_t y) {
            visited.emplace_back(x, y);
        });
        return visited;
    };
    CHECK(cells(BrushShape::square, 1) == std::vector<std::pair<int, int>>{{5, 5}});
    CHECK(cells(BrushShape::square, 2) == std::vector<std::pair<int, int>>{{4, 4}, {4, 5}, {5, 4}, {5, 5}});
    CHECK(cells(BrushShape::square, 3).size() == 9);
    CHECK(cells(BrushShape::round, 3).size() == 9);  // the corners are 1.41 away, within 1.5 + 0.05
    CHECK(cells(BrushShape::round, 4).size() == 12);  // the corners (2.12 away) are not
    CHECK(cells(BrushShape::round, 5).size() == 21);
}

TEST_CASE("Paint: a command and a stroke are one undo step each; undone, the bytes are the same; saved optimized") {
    auto document = documentOf(texturedTerrain(40, 40));
    const auto asRead = document.terrain();
    const TerrainEncoder terrainEncoder;
    const auto blendBytes = terrainEncoder.encodeBlendTileData(asRead);
    const TextureEditor textureEditor;
    TextureToolState textureToolState;

    // A disc of TestD (a class the map lacks): its cells, the class added, the edges blended.
    const auto painted = textureEditor.run(TextureEdit{PaintTexture{ShapeDisc{200, 200, 50}, "TestD", true}},
                                           document,
                                           textureToolState,
                                           palette());
    CHECK(painted.done);
    CHECK(painted.note.find("Paint TestD: ") == 0);
    CHECK(painted.note.find("texture class TestD added") != std::string::npos);
    CHECK(document.undoCount() == 1);
    CHECK(document.texturesEdited());
    const auto& terrain = document.terrain();
    REQUIRE(terrain.textureClasses.size() == 4);
    CHECK(terrain.textureClasses.at(3) == MapTextureClass{12, 9, 3, 0, "TestD"});
    auto paintedTerrain = terrain;
    TexturePainter texturePainter(paintedTerrain, true);
    CHECK(texturePainter.textureClass(20, 20, false) == 3);
    CHECK(texturePainter.textureClass(25, 20, true) == 0);  // the middle of cell 25 is 55 away
    CHECK(terrain.blendTileIndexes.at(cellOf(terrain, 25, 20)) != 0);  // blended towards the disc
    CHECK(document.takeChangedTerrain().has_value());
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(terrainEncoder.encodeBlendTileData(document.terrain()) == blendBytes);
    CHECK_FALSE(document.texturesEdited());
    REQUIRE(document.redo());

    // Without blends: only the cells.
    const auto unblended = textureEditor.run(TextureEdit{PaintTexture{ShapeRectangle{0, 0, 60, 60}, "TestB", false}},
                                             document,
                                             textureToolState,
                                             palette());
    CHECK(unblended.done);
    CHECK(document.terrain().blendTileIndexes.at(cellOf(document.terrain(), 6, 3)) == 0);
    // A shape that holds no cell's middle: refused, no step.
    CHECK(textureEditor
              .run(TextureEdit{PaintTexture{ShapeDisc{5000, 5000, 10}, "TestB", true}},
                   document,
                   textureToolState,
                   palette())
              .error);
    CHECK(document.undoCount() == 2);

    // Saved with the tables optimized: the same look, read back.
    auto optimized = document.terrain();
    REQUIRE(TileOptimizer().optimize(optimized, palette().globalTextureClasses));
    CHECK(looks(optimized) == looks(document.terrain()));

    // A stroke through the map editor: the press adds the class, the drag paints, the release blends; one
    // step, undone to the same terrain.
    MapEditor mapEditor(MapEditor::Game{});
    mapEditor.setTexturePalette(palette(), "TestA");
    mapEditor.open(&document, {"team"}, "team", {});
    const auto beforeStroke = document.terrain();
    const auto steps = document.undoCount();
    CHECK(mapEditor.run(commands::Edit{TextureEdit{UseTextureTool{TextureTool::paint}}}));
    CHECK(mapEditor.run(commands::Edit{TextureEdit{SetTexture{"TestC"}}}));
    CHECK(mapEditor.state().textureToolState.texture == "TestC");
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{100, 300}, {}, {}}}));
    CHECK(mapEditor.state().gesture == "paint");
    CHECK(mapEditor.run(commands::Edit{commands::Drag{commands::Point{300, 300}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Release{}}));
    CHECK(mapEditor.state().note.find("Paint TestC (") == 0);
    CHECK(document.undoCount() == steps + 1);
    auto strokeTerrain = document.terrain();
    TexturePainter strokePainter(strokeTerrain, true);
    for (int x = 10; x <= 30; ++x) {
        INFO("cell " << x);
        CHECK(strokePainter.textureClass(x, 30, true) == 2);  // every half cell on the way
    }
    CHECK(document.terrain().blendTileIndexes.at(cellOf(document.terrain(), 20, 32)) != 0);
    CHECK(mapEditor.run(commands::Edit{commands::Undo{}}));
    CHECK(document.terrain() == beforeStroke);
    // A stroke off the map with a texture the map lacks (TestD, before the disc): no step, the class not added.
    CHECK(mapEditor.run(commands::Edit{TextureEdit{SetTexture{"TestD"}}}));
    REQUIRE(document.undo());
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(mapEditor.run(commands::Edit{commands::Press{std::nullopt, {}, {}}}));
    CHECK_FALSE(mapEditor.run(commands::Edit{commands::Release{}}));
    CHECK(document.undoCount() == 0);
    CHECK(document.terrain() == asRead);
    REQUIRE(document.redoCount() == 3);  // nothing recorded: the redo steps stay (the stroke, the rectangle, the disc)
    REQUIRE(document.redo());
    REQUIRE(document.redo());

    // The eyedropper takes the texture under the cursor; fill and blend work at the press.
    CHECK(mapEditor.run(commands::Edit{TextureEdit{UseTextureTool{TextureTool::eyedropper}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{205, 205}, {}, {}}}));
    CHECK(mapEditor.run(commands::Edit{commands::Release{}}) == false);
    CHECK(mapEditor.state().textureToolState.texture == "TestD");
    CHECK(mapEditor.run(commands::Edit{TextureEdit{UseTextureTool{TextureTool::fill}}}));
    const auto stepsBeforeFill = document.undoCount();
    CHECK(mapEditor.run(commands::Edit{commands::Press{commands::Point{385, 385}, {}, {}}}));
    CHECK(document.undoCount() == stepsBeforeFill + 1);
    CHECK(mapEditor.state().note.find("Fill TestD: ") == 0);
}
