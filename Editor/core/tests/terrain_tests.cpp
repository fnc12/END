// The terrain model (terrain/map_terrain.h): HeightMapData and BlendTileData read like the engine
// reads them and written like WorldBuilder writes them, byte for byte for a map in the versions
// written (4 and 8), and the same terrain for older ones; the passability bits and the engine's rule
// that makes them from heights; terrain edits in MapDocument's undo history and its save; the model
// in the store and the agent server's terrain reads (GET /map/terrain, GET /map/terrain/at).
#include "agent/readers/store_terrain_reader.h"
#include "end_editor/editor_core_c.h"
#include "map_document.h"
#include "map_file.h"
#include "storage.h"
#include "temporary_folder.h"
#include "terrain/cliff_rule.h"
#include "terrain/terrain_block_copier.h"
#include "terrain/terrain_encoder.h"
#include "test_big_writer.h"
#include "test_commands.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <vector>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    MapFile parsed(const std::string& bytes) {
        MapFile map;
        std::string error;
        INFO(error);
        REQUIRE(parseMap(bytes, map, error));
        return map;
    }

    // The data of a top-level chunk of a parsed map.
    std::string_view chunkData(const MapFile& map, std::string_view name) {
        for (const auto& chunk: map.chunks) {
            if (chunk.name == name) {
                return std::string_view(map.data).substr(chunk.header + DataChunkReader::headerBytes,
                                                         chunk.end - chunk.header - DataChunkReader::headerBytes);
            }
        }
        FAIL("no chunk " << name);
        return {};
    }

    std::uint16_t chunkVersion(const MapFile& map, std::string_view name) {
        for (const auto& chunk: map.chunks) {
            if (chunk.name == name) {
                return chunk.version;
            }
        }
        return 0;
    }

    // A terrain of `width` x `height` samples (no border) in a BlendTileData version of its own: one
    // texture class, `blendTileCount` and `cliffInfoCount` records (counts as the file says them),
    // the per-cell indices and the passability bytes (rows as that version writes them) given.
    struct TerrainFixture {
        std::int32_t width = 4;
        std::int32_t height = 4;
        std::uint16_t blendTileVersion = 8;
        std::vector<std::uint8_t> heights;
        std::vector<std::int16_t> blendTileIndexes;
        std::vector<std::int16_t> cliffInfoIndexes;
        std::vector<std::uint8_t> cliffBytes;
        std::int32_t blendTileCount = 2;
        std::int32_t cliffInfoCount = 2;
    };

    std::string terrainFile(const TerrainFixture& terrainFixture) {
        const auto cells = std::size_t(terrainFixture.width * terrainFixture.height);
        ChunkWriter w;
        w.open("HeightMapData", 4);
        w.body.u32(std::uint32_t(terrainFixture.width)).u32(std::uint32_t(terrainFixture.height)).u32(0);
        w.body.u32(1).u32(std::uint32_t(terrainFixture.width - 1)).u32(std::uint32_t(terrainFixture.height - 1));
        w.body.u32(std::uint32_t(cells));
        for (std::size_t sample = 0; sample < cells; ++sample) {
            w.body.u8(terrainFixture.heights.empty() ? 16 : terrainFixture.heights.at(sample));
        }
        w.close();
        const auto version = terrainFixture.blendTileVersion;
        w.open("BlendTileData", version);
        w.body.u32(std::uint32_t(cells));
        const auto shorts = [&](const std::vector<std::int16_t>& values) {
            for (std::size_t cell = 0; cell < cells; ++cell) {
                w.body.u16(std::uint16_t(values.empty() ? 0 : values.at(cell)));
            }
        };
        shorts({});  // tiles: tile 0 of the one class
        shorts(terrainFixture.blendTileIndexes);
        if (version >= 6) {
            shorts({});
        }
        if (version >= 5) {
            shorts(terrainFixture.cliffInfoIndexes);
        }
        if (version >= 7) {
            for (const auto byte: terrainFixture.cliffBytes) {
                w.body.u8(byte);
            }
        }
        w.body.u32(4).u32(std::uint32_t(terrainFixture.blendTileCount));
        if (version >= 5) {
            w.body.u32(std::uint32_t(terrainFixture.cliffInfoCount));
        }
        w.body.u32(1).u32(0).u32(4).u32(2).u32(7);  // one class; its legacy int 7 must survive
        w.ascii("TestGrass");
        if (version >= 4) {
            w.body.u32(0).u32(0);
        }
        for (std::int32_t index = 1; index < terrainFixture.blendTileCount; ++index) {
            w.body.u32(1 << 2).u8(0).u8(1).u8(0).u8(0).u8(2).u8(0).u32(0xFFFFFFFFu).u32(0x7ADA0000);
        }
        if (version >= 5) {
            for (std::int32_t index = 1; index < terrainFixture.cliffInfoCount; ++index) {
                w.body.u32(0).floats({0, 0.25f, 0.5f, 0.25f, 0.5f, 0, 0, 0}).u8(1).u8(0);
            }
        }
        w.close();
        return w.file();
    }

    // The two terrain chunks of a map encoded, as a file of their own.
    std::string encodedFile(const MapTerrain& terrain) {
        const TerrainEncoder terrainEncoder;
        ChunkWriter w;
        w.open("HeightMapData", TerrainEncoder::heightMapVersion);
        w.body.append(terrainEncoder.encodeHeightMapData(terrain));
        w.close();
        w.open("BlendTileData", TerrainEncoder::blendTileVersion);
        w.body.append(terrainEncoder.encodeBlendTileData(terrain));
        w.close();
        return w.file();
    }

    // Each encoded chunk equals the chunk the map was read from.
    void checkEncodedAsRead(const MapFile& map) {
        const TerrainEncoder terrainEncoder;
        CHECK(terrainEncoder.encodeHeightMapData(map.terrain) == chunkData(map, "HeightMapData"));
        CHECK(terrainEncoder.encodeBlendTileData(map.terrain) == chunkData(map, "BlendTileData"));
    }
}

TEST_CASE("Terrain: the test map's chunks are encoded to their bytes") {
    for (const bool compressed: {false, true}) {
        const auto map = parsed(compressed ? refPack(testMap()) : testMap());
        CHECK(map.terrain.heightMapVersion == 4);
        CHECK(map.terrain.blendTileVersion == 8);
        CHECK(map.terrain.cellCliffState.size() == 4);  // 4 rows of (5 + 7) / 8 bytes
        CHECK(map.terrain.blendTiles.size() == 2);
        CHECK(map.terrain.blendTiles.at(1).inverted == 1);
        CHECK(map.terrain.blendTiles.at(1).customEdgeClass == -1);
        CHECK(map.terrain.cliffInfos.size() == 2);
        CHECK(map.terrain.repairedIndexes.empty());
        checkEncodedAsRead(map);
    }
}

TEST_CASE("Terrain: out-of-range indices read as 0 like the engine's, written back as the file had them") {
    TerrainFixture terrainFixture;
    terrainFixture.blendTileIndexes.assign(16, 0);
    terrainFixture.blendTileIndexes.at(5) = 9;  // only 2 blend tiles
    terrainFixture.blendTileIndexes.at(6) = 1;
    terrainFixture.cliffInfoIndexes.assign(16, 0);
    terrainFixture.cliffInfoIndexes.at(3) = -1;
    terrainFixture.cliffBytes = {0x01, 0x00, 0x02, 0x80};  // bits beyond the cells included
    const auto map = parsed(terrainFile(terrainFixture));
    CHECK(map.terrain.blendTileIndexes.at(5) == 0);
    CHECK(map.terrain.blendTileIndexes.at(6) == 1);
    CHECK(map.terrain.cliffInfoIndexes.at(3) == 0);
    REQUIRE(map.terrain.repairedIndexes.size() == 2);
    CHECK(map.terrain.repairedIndexes.at(0) == TerrainIndexRepair{TerrainCellLayer::cliffInfo, 3, -1});
    CHECK(map.terrain.repairedIndexes.at(1) == TerrainIndexRepair{TerrainCellLayer::blendTile, 5, 9});
    CHECK(map.warnings == std::vector<std::string>{"BlendTileData: 2 blend or cliff indices out of range"});
    CHECK(map.terrain.textureClasses.at(0).legacy == 7);
    checkEncodedAsRead(map);
}

TEST_CASE("Terrain: tables the file says have no records stay empty") {
    TerrainFixture terrainFixture;
    terrainFixture.cliffBytes.assign(4, 0);
    terrainFixture.blendTileCount = 0;
    terrainFixture.cliffInfoCount = 0;
    const auto map = parsed(terrainFile(terrainFixture));
    CHECK(map.terrain.blendTiles.empty());
    CHECK(map.terrain.cliffInfos.empty());
    checkEncodedAsRead(map);
}

TEST_CASE("Terrain: the passability bits and the engine's rule from heights") {
    const CliffRule cliffRule;
    MapTerrain terrain;
    terrain.width = 3;
    terrain.height = 2;
    terrain.heights = {0, 15, 0, 0, 0, 16};
    terrain.cellCliffState.assign(2, 0);
    // A step of 15 (9.375 units) is no cliff, 16 (10 units) is: more than PATHFIND_CLIFF_SLOPE_LIMIT_F.
    CHECK_FALSE(cliffRule.isCliffFromHeights(terrain, 0, 0));
    CHECK(cliffRule.isCliffFromHeights(terrain, 1, 0));
    cliffRule.initCliffFlagsFromHeights(terrain);
    CHECK_FALSE(cliffRule.cliffState(terrain, 0, 0));
    CHECK(cliffRule.cliffState(terrain, 1, 0));
    CHECK(terrain.cellCliffState == std::vector<std::uint8_t>{0x02, 0x00});
    // A painted bit is just a bit; outside the map nothing is set and nothing reads as set.
    cliffRule.setCliffState(terrain, 0, 1, true);
    CHECK(cliffRule.cliffState(terrain, 0, 1));
    cliffRule.setCliffState(terrain, 3, 0, true);
    cliffRule.setCliffState(terrain, -1, 0, true);
    CHECK(terrain.cellCliffState == std::vector<std::uint8_t>{0x02, 0x01});
    CHECK_FALSE(cliffRule.cliffState(terrain, 5, 5));
}

TEST_CASE("Terrain: older BlendTileData versions are read like the engine and written as version 8") {
    // Version 7: rows of (width + 1) / 8 bytes in the file; the last cells of a row, which it has no
    // bits for, come from the heights. 12 samples wide: 1 byte a row in the file, 2 in the engine.
    TerrainFixture terrainFixture;
    terrainFixture.width = 12;
    terrainFixture.height = 4;
    terrainFixture.blendTileVersion = 7;
    terrainFixture.heights.assign(48, 16);
    terrainFixture.heights.at(2 * 12 + 10) = 100;  // a peak: the 4 cells around sample (10, 2) are cliffs
    terrainFixture.cliffBytes = {0x01, 0x00, 0x00, 0x00};  // cell (0, 0) painted impassable
    const auto version7 = parsed(terrainFile(terrainFixture));
    const CliffRule cliffRule;
    CHECK(version7.terrain.cellCliffState.size() == 8);
    CHECK(cliffRule.cliffState(version7.terrain, 0, 0));
    CHECK(cliffRule.cliffState(version7.terrain, 9, 1));
    CHECK(cliffRule.cliffState(version7.terrain, 10, 1));
    CHECK(cliffRule.cliffState(version7.terrain, 9, 2));
    CHECK(cliffRule.cliffState(version7.terrain, 10, 2));
    CHECK_FALSE(cliffRule.cliffState(version7.terrain, 5, 1));
    // Written as version 8 (rows of 2 bytes) and read back: the same terrain.
    auto rewritten = parsed(encodedFile(version7.terrain));
    CHECK(chunkVersion(rewritten, "BlendTileData") == 8);
    CHECK(rewritten.terrain.blendTileVersion == 8);
    rewritten.terrain.blendTileVersion = 7;
    CHECK(rewritten.terrain == version7.terrain);

    // Version 6: no bits at all, every one from the heights (initCliffFlagsFromHeights).
    terrainFixture.blendTileVersion = 6;
    terrainFixture.cliffBytes.clear();
    const auto version6 = parsed(terrainFile(terrainFixture));
    CHECK_FALSE(cliffRule.cliffState(version6.terrain, 0, 0));
    CHECK(cliffRule.cliffState(version6.terrain, 9, 1));
    CHECK(cliffRule.cliffState(version6.terrain, 10, 2));
    auto rewritten6 = parsed(encodedFile(version6.terrain));
    rewritten6.terrain.blendTileVersion = 6;
    CHECK(rewritten6.terrain == version6.terrain);
}

TEST_CASE("Terrain edits are undo steps of MapDocument; save writes the terrain chunks only after one") {
    const auto original = testMap();
    MapDocument document(parsed(original));
    const auto asRead = document.terrain();
    REQUIRE(document.save() == original);

    // A sample raised and the four cells around it given the rule's bits.
    const CliffRule cliffRule;
    document.changeTerrain(TerrainRectangle{1, 1, 3, 3}, [&](MapTerrain& terrain) {
        terrain.heights.at(2 * 5 + 2) = 200;
        for (const auto& [x, y]: {std::pair{1, 1}, std::pair{2, 1}, std::pair{1, 2}, std::pair{2, 2}}) {
            cliffRule.setCellCliffFlagFromHeights(terrain, x, y);
        }
    });
    CHECK(document.undoCount() == 1);
    CHECK(document.lastChangedTerrain());
    CHECK(document.terrainEdited());
    CHECK(cliffRule.cliffState(document.terrain(), 2, 2));
    const auto edited = document.save();
    const auto saved = parsed(edited);
    CHECK(saved.terrain == document.terrain());
    CHECK(saved.terrain.heights.at(12) == 200);
    CHECK(chunkVersion(saved, "HeightMapData") == 4);
    CHECK(chunkVersion(saved, "BlendTileData") == 8);
    const auto originalMap = parsed(original);
    CHECK(saved.chunkNames == originalMap.chunkNames);
    CHECK(chunkData(saved, "ObjectsList") == chunkData(originalMap, "ObjectsList"));
    CHECK(chunkData(saved, "GlobalLighting") == chunkData(originalMap, "GlobalLighting"));

    // Undone: the terrain as read, and the file's own bytes again; redone: the edit again.
    REQUIRE(document.undo());
    CHECK(document.lastChangedTerrain());
    CHECK(document.terrain() == asRead);
    CHECK_FALSE(document.terrainEdited());
    CHECK(document.save() == original);
    REQUIRE(document.redo());
    CHECK(document.save() == edited);
    REQUIRE(document.undo());

    // A change that changes nothing is no step.
    document.changeTerrain(TerrainRectangle{0, 0, 5, 4}, [](MapTerrain& terrain) {
        terrain.heights.at(0) = terrain.heights.at(0);
    });
    CHECK(document.undoCount() == 0);

    // The tables: copied whole, put back by the undo.
    document.changeTerrainTables([](MapTerrain& terrain) {
        terrain.textureClasses.push_back(MapTextureClass{5, 4, 2, 0, "TestSand"});
        terrain.bitmapTileCount += 4;
    });
    CHECK(document.undoCount() == 1);
    CHECK(parsed(document.save()).terrain.textureClasses.size() == 3);
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);

    // In a group with an object edit: one step, undone together.
    document.begin();
    document.changeTerrain(TerrainRectangle{0, 0, 1, 1}, [](MapTerrain& terrain) {
        terrain.heights.at(0) = 99;
    });
    const auto placed = document.place("TestTree", 5, 5, 0, "teamPlyrRed");
    document.commit();
    CHECK(document.undoCount() == 1);
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(document.find(placed) == nullptr);
    CHECK(document.save() == original);
}

TEST_CASE("Terrain edits keep the 32 x 32 blocks they touch, across block edges") {
    TerrainFixture terrainFixture;
    terrainFixture.width = 70;
    terrainFixture.height = 40;
    terrainFixture.cliffBytes.assign(std::size_t(40 * 9), 0);
    const auto original = terrainFile(terrainFixture);
    MapDocument document(parsed(original));
    const auto asRead = document.terrain();

    const TerrainBlockCopier terrainBlockCopier;
    CHECK(terrainBlockCopier.blocksCovering(asRead, TerrainRectangle{30, 30, 34, 34}).size() == 4);
    CHECK(terrainBlockCopier.blocksCovering(asRead, TerrainRectangle{-5, -5, 0, 0}).empty());
    CHECK(terrainBlockCopier.blocksCovering(asRead, TerrainRectangle{0, 0, 100, 100}).size() == 6);

    // Samples on both sides of the block edges, and the far corner (a block of 6 x 8).
    const CliffRule cliffRule;
    document.changeTerrain(TerrainRectangle{31, 31, 33, 33}, [&](MapTerrain& terrain) {
        terrain.heights.at(31 * 70 + 31) = 1;
        terrain.heights.at(32 * 70 + 32) = 2;
        cliffRule.setCliffState(terrain, 31, 31, true);
        cliffRule.setCliffState(terrain, 32, 32, true);
    });
    document.changeTerrain(TerrainRectangle{69, 39, 70, 40}, [&](MapTerrain& terrain) {
        terrain.heights.at(39 * 70 + 69) = 3;
        terrain.tileIndexes.at(39 * 70 + 69) = 1;
        cliffRule.setCliffState(terrain, 69, 39, true);
    });
    CHECK(document.undoCount() == 2);
    const auto changed = document.terrain();
    REQUIRE(document.undo());
    REQUIRE(document.undo());
    CHECK(document.terrain() == asRead);
    CHECK(document.save() == original);
    REQUIRE(document.redo());
    REQUIRE(document.redo());
    CHECK(document.terrain() == changed);
    CHECK(parsed(document.save()).terrain == changed);
}

TEST_CASE("Terrain in the store and the agent server's terrain reads") {
    TemporaryFolder temporaryFolder("end-editor-terrain");
    const auto folder = temporaryFolder.path();
    writeBig(folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
    writeBig(folder / "INIZH.big",
             {{"Data\\INI\\Default\\Object.ini",
               "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"}});
    const auto dbPath = (folder / "store.sqlite").string();
    REQUIRE(end_editor_initialize(dbPath.c_str()));
    auto storage = makeStorage(dbPath);
    const auto send = [&](const std::string& command) {
        INFO(command);
        REQUIRE(std::string(end_editor_send(command.c_str())).empty());
        while (end_editor_pending_work() > 0) {
            end_editor_update();
        }
    };
    send("game.open\t" + argument(folder));
    agent::StoreTerrainReader storeTerrainReader(storage);
    CHECK_FALSE(storeTerrainReader.terrainSummary());
    send("map.open\t" + argument(std::string_view("maps/test map/test map.map")));
    REQUIRE(storage.get<MapRow>(1).state == "ready");

    const auto terrainSummary = storeTerrainReader.terrainSummary();
    REQUIRE(terrainSummary);
    CHECK(terrainSummary->heightMapVersion == 4);
    CHECK(terrainSummary->blendTileVersion == 8);
    CHECK(terrainSummary->width == 5);
    CHECK(terrainSummary->height == 4);
    CHECK(terrainSummary->border == 1);
    CHECK(terrainSummary->boundaries == std::vector<agent::TerrainBoundary>{{3, 2}});
    CHECK(terrainSummary->lowestHeight == 0);
    CHECK(terrainSummary->highestHeight == 38 * double(mapHeightScale));
    CHECK(terrainSummary->blendTileCount == 2);
    CHECK(terrainSummary->cliffInfoCount == 2);
    // TestGrass is tile 0, TestRock tiles 1..4: cell 1 is a TestRock tile, the other 19 grass.
    CHECK(terrainSummary->textureClasses ==
          std::vector<agent::TerrainTextureClass>{{"TestGrass", 0, 1, 1, 19}, {"TestRock", 1, 4, 2, 1}});
    CHECK(terrainSummary->edgeTextureClasses.empty());
    CHECK(terrainSummary->terrainPassability == agent::TerrainPassability{0, 0, 0});

    // Cell 1 is (1, 0): world x 0..10, y -10..0 (the border is one cell).
    const auto rock = storeTerrainReader.terrainPoint(5, -5);
    REQUIRE(rock);
    CHECK(rock->cellX == 1);
    CHECK(rock->cellY == 0);
    CHECK(rock->textureClass == "TestRock");
    CHECK(rock->tileIndex == ((2 << 2) | 1));
    CHECK_FALSE(rock->playable);
    const auto blended = storeTerrainReader.terrainPoint(5, 5);  // cell (1, 1) = 6: blend tile 1
    REQUIRE(blended);
    CHECK(blended->textureClass == "TestGrass");
    CHECK(blended->blendTileIndex == 1);
    CHECK(blended->playable);
    CHECK(blended->groundHeight == groundHeight(parsed(testMap()), 5, 5));
    const auto cliffInfo = storeTerrainReader.terrainPoint(15, 5);  // cell (2, 1) = 7: cliff info 1
    REQUIRE(cliffInfo);
    CHECK(cliffInfo->cliffInfoIndex == 1);
    CHECK_FALSE(cliffInfo->cliff);
    CHECK_FALSE(storeTerrainReader.terrainPoint(-15, 0));
    CHECK_FALSE(storeTerrainReader.terrainPoint(30, 0));  // past the last cell (x 3 of 5 samples)
    end_editor_shutdown();
}
