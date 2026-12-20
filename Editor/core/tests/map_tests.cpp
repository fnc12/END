#include "compression.h"
#include "data_chunk.h"
#include "editor_core.h"
#include "map_document.h"
#include "map_file.h"
#include "map_scene.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"
#include "test_fake_game.h"
#include "test_map_writer.h"
#include "test_w3d_writer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fstream>
#include <random>

using namespace end_editor;
using namespace end_editor_tests;
using Catch::Approx;

namespace {
    // `count` 32-bit pixels of one color (TGA order: blue, green, red, alpha).
    std::vector<std::uint8_t> pixels(std::size_t count, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        std::vector<std::uint8_t> result;
        for (std::size_t i = 0; i < count; ++i) {
            result.insert(result.end(), {b, g, r, 255});
        }
        return result;
    }

    // A game folder with the test map (compressed, in an archive), a loose uncompressed copy,
    // the terrain textures, Terrain.ini, Water.ini and a tree object with a model.
    void makeMapGameFolder(const std::filesystem::path& folder) {
        const std::string tree = squareMesh("TRUNK", "TTREE", "TTree.tga") +
                                 hierarchy("TTREE",
                                           {TestPivot{"ROOTTRANSFORM", 0xFFFFFFFFu, {0, 0, 0}, {0, 0, 0, 1}},
                                            TestPivot{"TOP", 0, {0, 0, 10}, {0, 0, 0, 1}}}) +
                                 hlod("TTREE", "TTREE", {{1, "TTREE.TRUNK"}});
        writeBig(folder / "MapsZH.big",
                 {{"Maps\\Test Map\\Test Map.map", refPack(testMap())}, {"Maps\\Test Map\\map.ini", "; not a map\n"}});
        writeBig(folder / "TerrainZH.big",
                 {{"Art\\Terrain\\TGrass.tga", tga(64, 64, pixels(64 * 64, 0, 200, 0))},
                  {"Art\\Terrain\\TRock.tga", tga(128, 128, pixels(128 * 128, 120, 120, 120))}});
        writeBig(folder / "W3DZH.big",
                 {{"Art\\W3D\\TTree.w3d", tree},
                  {"Art\\Textures\\TTree.tga", tga(1, 1, {0, 128, 0, 255})},
                  {"Art\\Textures\\TWWater01.tga", tga(2, 2, pixels(4, 0, 0, 255))}});
        writeBig(folder / "INIZH.big",
                 {{"Data\\INI\\Terrain.ini",
                   "Terrain TestGrass\n  Texture = TGrass.tga\n  Class = GRASS\nEnd\n"
                   "Terrain TestRock\n  Texture = TRock.tga\nEnd\n"},
                  {"Data\\INI\\Water.ini",
                   "WaterSet AFTERNOON\n  WaterTexture = TSWater.tga\n"
                   "  DiffuseColor = R:255 G:255 B:255 A:255\n"
                   "  TransparentDiffuseColor = R:255 G:255 B:255 A:153\nEnd\n"
                   "WaterTransparency\n  StandingWaterColor = R:128 G:128 B:255\n"
                   "  StandingWaterTexture = TWWater01.tga\nEnd\n"},
                  {"Data\\INI\\Object\\Trees.ini",
                   "Object TestTree\n  Draw = W3DModelDraw M\n"
                   "    DefaultConditionState\n      Model = TTree\n    End\n  End\nEnd\n"}});
        std::filesystem::create_directories(folder / "Maps" / "Loose");
        std::ofstream(folder / "Maps" / "Loose" / "Loose.map", std::ios::binary) << testMap();
    }

    MapFile parsed(const std::string& bytes) {
        MapFile map;
        std::string error;
        REQUIRE(parseMap(bytes, map, error));
        CHECK(error.empty());
        return map;
    }
}

TEST_CASE("RefPack round trip") {
    std::mt19937 random(7);
    std::string input;
    for (int i = 0; i < 3000; ++i) {
        input.push_back(char('a' + random() % 3));  // short repeats: short and medium copies
    }
    input += std::string(2000, 'x');  // a long run: long copies
    for (int i = 0; i < 500; ++i) {
        input.push_back(char(random()));  // noise: literal blocks
    }
    input += input.substr(100, 1500);  // far copy
    const auto packed = refPack(input);
    CHECK(packed.size() < input.size());
    CHECK(isCompressedGameData(packed));

    std::string out, error;
    REQUIRE(decompressGameData(packed, out, error));
    CHECK(out == input);

    // Damaged streams fail instead of overrunning.
    for (const std::size_t cut: {std::size_t(9), packed.size() / 2, packed.size() - 1}) {
        std::string broken = packed.substr(0, cut);
        CHECK_FALSE(decompressGameData(broken, out, error));
    }
    std::string wrongSize = packed;
    wrongSize[4] = char(wrongSize[4] + 1);
    CHECK_FALSE(decompressGameData(wrongSize, out, error));

    // Not compressed: copied as is.
    REQUIRE(decompressGameData("CkMp1234", out, error));
    CHECK(out == "CkMp1234");
}

TEST_CASE("Map chunks") {
    for (const bool compressed: {false, true}) {
        const auto map = parsed(compressed ? refPack(testMap()) : testMap());
        CHECK(map.warnings.empty());
        CHECK(map.terrain.width == 5);
        CHECK(map.terrain.height == 4);
        CHECK(map.terrain.border == 1);
        REQUIRE(map.terrain.boundaries.size() == 1);
        CHECK(map.terrain.boundaries[0] == TerrainBoundary{3, 2});
        REQUIRE(map.terrain.heights.size() == 20);
        CHECK(map.terrain.heights[19] == 38);

        REQUIRE(map.terrain.blendTileVersion == 8);
        CHECK(map.terrain.tileIndexes[1] == ((2 << 2) | 1));
        CHECK(map.terrain.blendTileIndexes[6] == 1);
        CHECK(map.terrain.cliffInfoIndexes[7] == 1);
        REQUIRE(map.terrain.textureClasses.size() == 2);
        CHECK(map.terrain.textureClasses[1].name == "TestRock");
        CHECK(map.terrain.textureClasses[1].width == 2);
        REQUIRE(map.terrain.blendTiles.size() == 2);
        CHECK(map.terrain.blendTiles[1].tile == (3 << 2));
        CHECK(map.terrain.blendTiles[1].horizontal);
        CHECK(map.terrain.blendTiles[1].inverted == 1);
        REQUIRE(map.terrain.cliffInfos.size() == 2);
        CHECK(map.terrain.cliffInfos[1].flip);
        CHECK(map.terrain.cliffInfos[1].uv[1] == Approx(-0.03125f));

        REQUIRE(map.objects.size() == 2);
        const auto& tree = map.objects[0];
        CHECK(tree.templateName == "TestTree");
        CHECK(tree.x == 15);
        CHECK(tree.z == 2);
        CHECK(tree.angle == Approx(1.5f));
        REQUIRE(tree.properties.size() == 5);
        CHECK(findDictValue(tree.properties, "objectInitialHealth")->data == DictValue::Data(std::int32_t(100)));
        CHECK(findDictValue(tree.properties, "objectScale")->toString() == "1.5");
        CHECK(findDictValue(tree.properties, "objectIndestructible")->toString() == "true");
        CHECK(findDictValue(tree.properties, "objectName")->text() == "Oak");
        CHECK(std::holds_alternative<UnicodeText>(findDictValue(tree.properties, "objectName")->data));

        REQUIRE(map.polygons.size() == 2);
        CHECK(map.polygons[0].water);
        CHECK(map.polygons[0].points.size() == 4);
        CHECK_FALSE(map.polygons[1].water);

        REQUIRE(map.sides.size() == 1);
        CHECK(findDictValue(map.sides[0].player, "playerName")->text() == "PlyrRed");
        REQUIRE(map.teams.size() == 1);
        CHECK(findDictValue(map.worldInfo, "weather")->data == DictValue::Data(std::int32_t(1)));
        REQUIRE(map.hasLighting);
        CHECK(map.lighting.timeOfDay == 2);
        CHECK(map.lighting.terrain[1].ambient[0] == Approx(0.5f));
        CHECK(map.lighting.objects[1].ambient[0] == Approx(0.25f));
        CHECK(map.lighting.shadowColor == 0x7F000000u);
        CHECK(map.chunkNames.back() == "MapPreview");
        CHECK(groundHeight(map, 0, 0) == Approx(12 * mapHeightScale));  // vertex (1, 1)
        CHECK(groundHeight(map, 5, 0) == Approx(13 * mapHeightScale));
    }
}

TEST_CASE("Damaged maps give warnings or an error, not a crash") {
    const auto bytes = testMap();
    std::string error;
    MapFile map;
    CHECK_FALSE(parseMap("not a map", map, error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(parseMap(bytes.substr(0, 40), map, error));

    // Cut anywhere: either an error or a map with warnings.
    for (std::size_t cut = 50; cut < bytes.size(); cut += 37) {
        MapFile cutMap;
        std::string cutError;
        if (parseMap(bytes.substr(0, cut), cutMap, cutError)) {
            CHECK_FALSE(cutMap.terrain.heights.empty());
        } else {
            CHECK_FALSE(cutError.empty());
        }
    }

    // A broken chunk is skipped; the chunks after it still load.
    auto damaged = bytes;
    const auto blendMarker = damaged.find(std::string("\x00\x00\xDA\x7A", 4));
    REQUIRE(blendMarker != std::string::npos);
    damaged[blendMarker + 2] = 0;
    MapFile damagedMap;
    REQUIRE(parseMap(damaged, damagedMap, error));
    CHECK(damagedMap.terrain.blendTileVersion == 0);
    CHECK_FALSE(damagedMap.warnings.empty());
    CHECK(damagedMap.objects.size() == 2);
}

TEST_CASE("Polygon triangulation") {
    // An L shape, both windings: 6 corners -> 4 triangles covering its area (3 squares).
    std::vector<std::array<float, 2>> outline{{0, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 2}, {0, 2}};
    for (int pass = 0; pass < 2; ++pass) {
        const auto indices = triangulatePolygon(outline);
        REQUIRE(indices.size() == 12);
        float area = 0;
        for (std::size_t i = 0; i < indices.size(); i += 3) {
            const auto &a = outline[indices[i]], &b = outline[indices[i + 1]], &c = outline[indices[i + 2]];
            area += std::abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) / 2;
        }
        CHECK(area == Approx(3));
        std::reverse(outline.begin(), outline.end());
    }
    CHECK(triangulatePolygon({{0, 0}, {1, 0}}).empty());
}

TEST_CASE("Map scene: terrain, water, objects") {
    const TemporaryFolder temporaryFolder("map-scene");
    const auto& folder = temporaryFolder.path();
    makeMapGameFolder(folder);
    GameFiles files;
    std::vector<std::string> warnings;
    std::string error;
    REQUIRE(files.mount({folder}, warnings, error));
    const auto map = parsed(testMap());
    ObjectInfo tree;
    tree.name = "TestTree";
    tree.model = "TTree";
    const auto scene = buildMapScene(map, files);
    CHECK(scene.warnings.empty());

    // Atlas: grass (64 px), rock (128 px) and the placeholder, each with a 4 px border.
    CHECK(scene.atlas.width == 2048);
    CHECK(scene.atlas.height == 136);
    REQUIRE(scene.chunks.size() == 1);
    const auto& chunk = scene.chunks[0];
    CHECK(chunk.vertices.size() == 4 * 4 * 3);
    CHECK(chunk.indices.size() == 6 * 4 * 3);

    // Cell 0 is at the map's corner, one cell outside the playable area.
    const auto& first = chunk.vertices[0];
    CHECK(first.position[0] == -10);
    CHECK(first.position[1] == -10);
    CHECK(first.position[2] == 0);
    CHECK(chunk.vertices[2].position[2] == Approx(12 * mapHeightScale));  // corner (1, 1)

    // Cell 1: rock tile 2 -> column 1, bottom row, east half, south half of the 128 px image
    // (placed first, at 4, 4).
    const auto& rock = chunk.vertices[4];
    CHECK(rock.uv[0] * 2048 == Approx(4 + 64 + 32));
    CHECK(rock.uv[1] * 136 == Approx(4 + 64 + 64));  // corner 0 is the piece's bottom left
    CHECK(chunk.vertices[6].uv[1] * 136 == Approx(4 + 64 + 32));

    // Cell 6 (x 1, y 1): rock blended over grass, horizontal inverted: west corners rock.
    const auto* blended = &chunk.vertices[(1 * 4 + 1) * 4];
    CHECK(blended[0].alpha[0] == 1);
    CHECK(blended[1].alpha[0] == 0);
    CHECK(blended[2].alpha[0] == 0);
    CHECK(blended[3].alpha[0] == 1);
    CHECK(blended[0].blendUv[0] != blended[0].uv[0]);

    // Cell 7: cliff stretched corners, relative to the grass slot's bottom left (slot at 140, 4).
    const auto* cliff = &chunk.vertices[(1 * 4 + 2) * 4];
    CHECK(cliff[0].uv[0] * 2048 == Approx(140));
    CHECK(cliff[0].uv[1] * 136 == Approx(4 + 64 - 64));
    CHECK(cliff[1].uv[0] * 2048 == Approx(140 + 32));

    CHECK(scene.playable == std::array<float, 4>{0, 0, 30, 20});

    REQUIRE(scene.water.size() == 1);
    CHECK(scene.water[0].height == 7);
    CHECK(scene.water[0].indices.size() == 6);
    CHECK(scene.waterTexture.width == 2);
    CHECK(scene.waterLook.transparentDiffuse[3] == Approx(0.6f));
    CHECK(scene.waterLook.standingColor[2] == Approx(1));

    const auto findObject = [&](const std::string& name) {
        return name == "TestTree" ? &tree : nullptr;
    };
    REQUIRE(map.objects.size() == 2);
    const auto placedTree = resolveObject(map, map.objects[0], findObject);
    CHECK(placedTree.kind == "model");
    CHECK(placedTree.model == "TTree");
    CHECK(placedTree.color == 0xFF0000);
    CHECK(placedTree.z == Approx(groundHeight(map, 15, 5) + 2));
    const auto placedWaypoint = resolveObject(map, map.objects[1], findObject);
    CHECK(placedWaypoint.kind == "waypoint");
    // Player_1_Start: start position 1's waypoint, in its color.
    CHECK(placedWaypoint.start == 1);
    CHECK(placedWaypoint.color == startPositionColor(1));
    CHECK(placedTree.start == 0);
}

// The owner's playtest bug (19/12/2026): the editor's map list had none of END's official maps
// ("Straight to Hormuz", "Pripyat V3" in the EndMaps.big of the game), only EA's .map files.
// The release puts the editor next to the game (END\Game and END\Editor; END.app beside END
// Editor.app): the client finds that END (end.game) and the core lists the official maps of its
// EndMaps.big, else those of the game chosen for Play.
TEST_CASE("EditorCore lists END's official maps of the game next to it and the user's .endmap files") {
    const TemporaryFolder temporaryFolder("map-official");
    const auto& folder = temporaryFolder.path();
    makeMapGameFolder(folder);
    // The user's maps and END outside the game folder (map.save never writes into it).
    const TemporaryFolder outsideTemporaryFolder("map-official-outside");
    const auto& outside = outsideTemporaryFolder.path();
    const auto userMaps = outside / "User" / "Maps";
    std::filesystem::create_directories(userMaps);
    const auto gameFolder = outside / "END" / "Game";
    std::filesystem::create_directories(gameFolder);
    std::filesystem::create_directories(outside / "END" / "Editor");
    const auto endApp = makeFakeGame(gameFolder);
    // Where the release puts EndMaps.big: next to END.exe, in END.app's Contents/Resources.
    const auto archiveFolder = [](const std::filesystem::path& app) {
        const auto folder = std::filesystem::is_directory(app) ? app / "Contents" / "Resources" : app.parent_path();
        std::filesystem::create_directories(folder);
        return folder;
    };
    const auto dbPath = (folder / "store.sqlite").string();
    EditorCore core(dbPath);
    auto reader = makeStorage(dbPath);
    const auto run = [&] {
        while (core.hasPendingWork()) {
            core.update();
        }
    };
    const auto listed = [&](const std::string& name) {
        using namespace sqlite_orm;
        const auto rows = reader.get_all<MapListRow>(where(c(&MapListRow::name) == name));
        return rows.size() == 1 ? rows.front() : MapListRow{};
    };

    // No END found and no game chosen (not the default one either, on macOS /Applications/END.app).
    REQUIRE(core.send("play.app\t" + argument(outside / "no game")).empty());
    REQUIRE(core.send("maps.user\t" + argument(userMaps)).empty());
    REQUIRE(core.send("game.open\t" + argument(folder)).empty());
    run();
    REQUIRE(reader.get<StatusRow>(1).state == "ready");
    // The client says why the list has none of END's official maps.
    CHECK(reader.get<StatusRow>(1).endMapsNote.find("END was not found next to the editor") != std::string::npos);

    // An END map, as the editor saves it, to be official and user maps below.
    REQUIRE(core.send("map.open\tmaps/test map/test map.map").empty());
    run();
    REQUIRE(reader.get<MapRow>(1).state == "ready");
    const auto saved = userMaps / "Bay of Pigs" / "Bay of Pigs.endmap";
    REQUIRE(core.send("map.save\t" + argument(saved)).empty());
    run();
    INFO(reader.get<MapRow>(1).editMessage);
    REQUIRE(std::filesystem::exists(saved));
    std::ifstream savedFile(saved, std::ios::binary);
    const std::string endMap{std::istreambuf_iterator<char>(savedFile), std::istreambuf_iterator<char>()};
    savedFile.close();
    writeBig(archiveFolder(endApp) / "EndMaps.big",
             {{"Maps\\Straight to Hormuz\\Straight to Hormuz.endmap", endMap},
              {"Maps\\Pripyat V3\\Pripyat V3.endmap", endMap}});

    // END next to the editor, no game chosen: its official maps, and Play starts it.
    REQUIRE(core.send("play.app\t").empty());
    REQUIRE(core.send("end.game\t" + argument(endApp)).empty());
    REQUIRE(core.send("game.open\t" + argument(folder)).empty());
    run();
    REQUIRE(reader.get<StatusRow>(1).state == "ready");
    CHECK(reader.get<StatusRow>(1).endMapsNote.empty());
    CHECK(reader.get<PlayRow>(1).appResolved == endApp.string());
    const auto hormuz = listed("Straight to Hormuz");
    CHECK(hormuz.source == "EndMaps.big");
    CHECK(hormuz.path == "maps/straight to hormuz/straight to hormuz.endmap");
    CHECK(listed("Pripyat V3").source == "EndMaps.big");
    CHECK(listed("Test Map").source == "MapsZH.big");
    const auto bayOfPigs = listed("Bay of Pigs");
    CHECK(bayOfPigs.source == "User maps");
    CHECK(bayOfPigs.path == saved.string());
    CHECK(reader.count<MapListRow>() == 5);  // with the loose Loose.map

    // An official map opens from the archive.
    REQUIRE(core.send("map.open\t" + argument(hormuz.path)).empty());
    run();
    CHECK(reader.get<MapRow>(1).state == "ready");
    CHECK(reader.get<MapRow>(1).name == "Straight to Hormuz");

    // One map is one copy, as in WC3's editor: an official map opens read only. Save offers a new
    // name, and neither Save As nor Save takes an official map's name.
    CHECK(reader.get<MapRow>(1).savedPath.empty());
    CHECK(reader.get<MapRow>(1).saveName == "Straight to Hormuz (my edit)");
    const auto officialCopy = userMaps / "straight to HORMUZ" / "straight to HORMUZ.endmap";
    REQUIRE(core.send("map.save_as\tstraight to HORMUZ").empty());
    run();
    CHECK(reader.get<MapRow>(1).editMessage.find("is one of END's official maps") != std::string::npos);
    CHECK(reader.get<MapRow>(1).editMessage.find("\"Straight to Hormuz (my edit)\"") != std::string::npos);
    REQUIRE(core.send("map.save\t" + argument(officialCopy)).empty());
    run();
    CHECK(reader.get<MapRow>(1).editMessage.find("is one of END's official maps") != std::string::npos);
    CHECK_FALSE(std::filesystem::exists(officialCopy.parent_path()));
    CHECK(reader.get<MapRow>(1).savedPath.empty());
    // END's map builders (end-editor-cli --build-official-maps) save official maps: the archive
    // EndMaps.big is made of them. Only that switch lets the save through.
    {
        const TemporaryFolder builderTemporaryFolder("map-official-builder");
        const auto builderDbPath = (builderTemporaryFolder.path() / "store.sqlite").string();
        EditorCore builderCore(builderDbPath);
        auto builderReader = makeStorage(builderDbPath);
        const auto runBuilder = [&] {
            while (builderCore.hasPendingWork()) {
                builderCore.update();
            }
        };
        builderCore.allowOfficialMapSaves();
        REQUIRE(builderCore.send("play.app\t").empty());
        REQUIRE(builderCore.send("end.game\t" + argument(endApp)).empty());
        REQUIRE(builderCore.send("game.open\t" + argument(folder)).empty());
        runBuilder();
        REQUIRE(builderCore.send("map.open\t" + argument(hormuz.path)).empty());
        runBuilder();
        REQUIRE(builderCore.send("map.save\t" + argument(officialCopy)).empty());
        runBuilder();
        CHECK(builderReader.get<MapRow>(1).editMessage.starts_with("Saved " + officialCopy.string()));
        CHECK(std::filesystem::exists(officialCopy));
        std::filesystem::remove_all(officialCopy.parent_path());
    }
    // Under the offered name it is the user's map, saved over from then on: one file.
    REQUIRE(core.send("map.save_as\tStraight to Hormuz (my edit)").empty());
    run();
    const auto myEdit = userMaps / "Straight to Hormuz (my edit)" / "Straight to Hormuz (my edit).endmap";
    CHECK(reader.get<MapRow>(1).savedPath == myEdit.string());
    REQUIRE(core.send("map.save\t" + argument(myEdit)).empty());
    run();
    CHECK(reader.get<MapRow>(1).editMessage.starts_with("Saved " + myEdit.string()));
    CHECK(std::distance(std::filesystem::directory_iterator(myEdit.parent_path()),
                        std::filesystem::directory_iterator()) == 1);
    // A user map opens as the file it is, and Save writes that file, no copy.
    REQUIRE(core.send("map.open\t" + argument(saved)).empty());
    run();
    CHECK(reader.get<MapRow>(1).savedPath == saved.string());
    CHECK(reader.get<MapRow>(1).saveName == "Bay of Pigs");
    REQUIRE(core.send("map.save\t" + argument(saved)).empty());
    run();
    CHECK(reader.get<MapRow>(1).editMessage.starts_with("Saved " + saved.string()));
    CHECK(std::distance(std::filesystem::directory_iterator(saved.parent_path()),
                        std::filesystem::directory_iterator()) == 1);

    // An old copy of an official map in the user Maps folder (from before the editor refused it):
    // the list tells the two apart, never two "Pripyat V3".
    const auto oldCopy = userMaps / "Pripyat V3" / "Pripyat V3.endmap";
    std::filesystem::create_directories(oldCopy.parent_path());
    std::filesystem::copy_file(saved, oldCopy);
    REQUIRE(core.send("maps.user\t" + argument(userMaps)).empty());
    run();
    CHECK(listed("Pripyat V3").name.empty());
    CHECK(listed("Pripyat V3 (Official)").source == "EndMaps.big");
    CHECK(listed("Pripyat V3 (My map)").path == oldCopy.string());
    std::filesystem::remove_all(oldCopy.parent_path());
    std::filesystem::remove_all(myEdit.parent_path());
    REQUIRE(core.send("maps.user\t" + argument(userMaps)).empty());
    run();

    // A game chosen for Play: its official maps first, then those of the END next to the editor.
    const auto otherFolder = outside / "Other END";
    std::filesystem::create_directories(otherFolder);
    const auto otherApp = makeFakeGame(otherFolder);
    writeBig(archiveFolder(otherApp) / "EndMaps.big", {{"Maps\\Pripyat V3\\Pripyat V3.endmap", endMap}});
    REQUIRE(core.send("play.app\t" + argument(otherApp)).empty());
    run();
    CHECK(listed("Pripyat V3").source == "EndMaps.big");
    CHECK(listed("Straight to Hormuz").source == "EndMaps.big");
    CHECK(reader.get<StatusRow>(1).endMapsNote.empty());

    // No END next to the editor and a chosen game without EndMaps.big: none, and the note again, at once.
    REQUIRE(core.send("end.game\t").empty());
    REQUIRE(core.send("play.app\t" + argument(outside / "no game")).empty());
    run();
    CHECK(listed("Straight to Hormuz").name.empty());
    CHECK(listed("Bay of Pigs").source == "User maps");
    CHECK_FALSE(reader.get<StatusRow>(1).endMapsNote.empty());
}

TEST_CASE("EditorCore lists and opens maps") {
    const TemporaryFolder temporaryFolder("map-core");
    const auto& folder = temporaryFolder.path();
    makeMapGameFolder(folder);
    const auto dbPath = (folder / "store.sqlite").string();
    EditorCore core(dbPath);
    auto reader = makeStorage(dbPath);

    CHECK(core.send("map.open\tmaps/test map/test map.map") == "error:no_game");
    // No game app: the default one (on macOS /Applications/END.app) would add its official maps.
    REQUIRE(core.send("play.app\t" + argument(folder / "no game")).empty());
    REQUIRE(core.send("game.open\t" + argument(folder)).empty());
    core.update();
    REQUIRE(reader.get<StatusRow>(1).state == "ready");
    auto maps = reader.get_all<MapListRow>(sqlite_orm::order_by(&MapListRow::path));
    REQUIRE(maps.size() == 2);
    CHECK(maps[0].name == "Loose");
    CHECK(maps[0].source.find("Loose.map") != std::string::npos);
    CHECK(maps[1].name == "Test Map");
    CHECK(maps[1].source == "MapsZH.big");
    CHECK(reader.get<MapRow>(1).state == "idle");
    // A map opens a slice per update (as many steps as fit in one on a fast machine): the updates
    // until it is no longer "loading"; its models come after.
    const auto opened = [&] {
        for (int updates = 0; updates < 100 && reader.get<MapRow>(1).state == "loading"; ++updates) {
            core.update();
        }
        return reader.get<MapRow>(1);
    };

    CHECK(core.send("map.open") == "error:missing_argument");
    REQUIRE(core.send("map.open\t" + argument(maps[1].path)).empty());
    CHECK(reader.get<MapRow>(1).state == "loading");
    auto row = opened();
    REQUIRE(row.state == "ready");
    CHECK(row.name == "Test Map");
    CHECK(row.width == 5);
    CHECK(row.heights.size() == 20);
    CHECK(row.lighting.size() == 18 * 4);
    CHECK(row.objectCount == 2);
    CHECK(row.modelCount == 1);
    CHECK(row.modelsLoaded == 0);
    CHECK(row.waterA == Approx(0.6));
    CHECK(reader.count<MapTerrainRow>() == 1);
    CHECK(reader.count<MapWaterRow>() == 1);
    CHECK(reader.count<MapTextureRow>() == 2);
    CHECK(reader.count<MapPropertyRow>() == 7);
    CHECK(reader.count<MapWarningRow>() == 0);
    const auto objects = reader.get_all<MapObjectRow>(sqlite_orm::order_by(&MapObjectRow::id));
    REQUIRE(objects.size() == 2);
    CHECK(objects[0].modelId == 1);
    CHECK(objects[1].modelId == 0);
    CHECK(reader.get<MapModelRow>(1).state == "pending");

    // An edit runs in the next update, before the models still to load.
    REQUIRE(core.send("map.move\t1\t16\t6").empty());
    core.update();
    CHECK(reader.get<MapObjectRow>(1).x == 16);
    CHECK(reader.get<MapModelRow>(1).state == "pending");

    // Models come in the next updates.
    REQUIRE(core.hasPendingWork());
    while (core.hasPendingWork()) {
        core.update();
    }
    const auto model = reader.get<MapModelRow>(1);
    CHECK(model.state == "ready");
    CHECK(model.maxZ == Approx(10));  // the trunk hangs on bone TOP, 10 units up
    CHECK(reader.get<MapRow>(1).modelsLoaded == 1);
    CHECK(reader.get<MapRow>(1).modelRevision > row.modelRevision);
    CHECK(reader.count<MapModelPartRow>() == 1);
    CHECK(reader.count<MapModelTextureRow>() == 1);

    // The loose, uncompressed copy, and a file path.
    REQUIRE(core.send("map.open\t" + argument(maps[0].path)).empty());
    CHECK(opened().state == "ready");
    REQUIRE(core.send("map.open\t" + argument(folder / "Maps" / "Loose" / "Loose.map")).empty());
    CHECK(opened().state == "ready");
    CHECK(reader.get<MapRow>(1).name == "Loose");
    REQUIRE(core.send("map.open\tmaps/none/none.map").empty());
    core.update();
    CHECK(reader.get<MapRow>(1).state == "error");
    CHECK(reader.count<MapObjectRow>() == 0);
}

TEST_CASE("A map opens a slice per update: progress, a newer map.open drops it, the preview goes first") {
    const TemporaryFolder temporaryFolder("map-slices");
    const auto& folder = temporaryFolder.path();
    makeMapGameFolder(folder);
    const auto dbPath = (folder / "store.sqlite").string();
    EditorCore core(dbPath);
    core.setSliceBudget(std::chrono::milliseconds(0));  // one step per update
    auto reader = makeStorage(dbPath);
    REQUIRE(core.send("game.open\t" + argument(folder)).empty());
    core.update();
    const auto loose = (folder / "Maps" / "Loose" / "Loose.map").string();

    // The first update reads the map and writes its first step; the row stays "loading" with its
    // progress and what is being written, without a new revision, until the last step.
    REQUIRE(core.send("map.open\tmaps/test map/test map.map").empty());
    const auto asked = reader.get<MapRow>(1);
    CHECK(asked.state == "loading");
    CHECK(asked.progress == 0);
    core.update();
    auto row = reader.get<MapRow>(1);
    CHECK(row.state == "loading");
    CHECK(row.revision == asked.revision);
    CHECK(row.progress > 0);
    CHECK(row.progress < 1);
    CHECK(reader.count<MapTextureRow>() == 2);
    CHECK(reader.count<MapObjectRow>() == 0);
    // A model asked meanwhile does not wait for the map; an edit does.
    REQUIRE(core.send("model.open\tTTree").empty());
    REQUIRE(core.send("map.move\t1\t16\t6").empty());
    core.update();
    CHECK(reader.get<ModelRow>(1).state == "ready");
    CHECK(reader.get<MapRow>(1).state == "loading");
    double progress = row.progress;
    int updates = 0;
    while (reader.get<MapRow>(1).state == "loading" && updates < 20) {
        core.update();
        ++updates;
        row = reader.get<MapRow>(1);
        CHECK(row.progress >= progress);
        progress = row.progress;
        if (row.state == "loading") {
            CHECK_FALSE(row.message.empty());
        }
    }
    CHECK(updates > 2);
    REQUIRE(row.state == "ready");
    CHECK(row.progress == 1);
    CHECK(row.revision > asked.revision);
    CHECK(reader.count<MapObjectRow>() == 2);
    CHECK(reader.count<MapTerrainRow>() == 1);
    CHECK(reader.count<MapWaterRow>() == 1);
    CHECK(reader.count<MapPropertyRow>() == 7);
    core.update();  // the edit, after the map is ready
    CHECK(reader.get<MapObjectRow>(1).x == 16);

    // A newer map.open while one is being opened: the first never becomes ready, the newest wins.
    REQUIRE(core.send("map.open\tmaps/test map/test map.map").empty());
    core.update();
    core.update();
    CHECK(reader.get<MapRow>(1).state == "loading");
    REQUIRE(core.send("map.open\t" + argument(loose)).empty());
    std::vector<std::string> states;
    while (core.hasPendingWork()) {
        core.update();
        const auto now = reader.get<MapRow>(1);
        if (now.state != "loading") {
            states.push_back(now.state + " " + now.path);
        }
    }
    REQUIRE_FALSE(states.empty());
    CHECK(states.front() == "ready " + loose);
    CHECK(reader.get<MapRow>(1).name == "Loose");
    CHECK(reader.count<MapObjectRow>() == 2);
    CHECK(reader.count<MapTerrainRow>() == 1);
    CHECK(reader.count<MapTextureRow>() == 2);
    CHECK(reader.count<MapPropertyRow>() == 7);
    CHECK(reader.get<MapObjectRow>(1).x != 16);  // the loose copy, not the edited map
}

TEST_CASE("Terrain.ini copies of later folders fill in missing names") {
    const TemporaryFolder modTemporaryFolder("terrain-mod");
    const auto& mod = modTemporaryFolder.path();
    const TemporaryFolder baseTemporaryFolder("terrain-base");
    const auto& base = baseTemporaryFolder.path();
    writeBig(mod / "INIZH.big", {{"Data\\INI\\Terrain.ini", "Terrain TestGrass\n  Texture = TGrass.tga\nEnd\n"}});
    writeBig(base / "INI.big",
             {{"Data\\INI\\Terrain.ini",
               "Terrain TestGrass\n  Texture = Old.tga\nEnd\n"
               "Terrain TestRock\n  Texture = TRock.tga\nEnd\n"}});
    writeBig(base / "Terrain.big",
             {{"Art\\Terrain\\TGrass.tga", tga(64, 64, pixels(64 * 64, 0, 200, 0))},
              {"Art\\Terrain\\TRock.tga", tga(128, 128, pixels(128 * 128, 120, 120, 120))}});
    GameFiles files;
    std::vector<std::string> warnings;
    std::string error;
    REQUIRE(files.mount({mod, base}, warnings, error));
    CHECK(files.readEach("data/ini/terrain.ini", [](const std::string&) {}) == 2);
    const auto scene = buildMapScene(parsed(testMap()), files);
    CHECK(scene.warnings.empty());
    // Grass came from the first copy: its texture is green, not the placeholder.
    const auto& uv = scene.chunks[0].vertices[0].uv;
    const auto x = std::size_t(uv[0] * float(scene.atlas.width)),
               y = std::size_t(uv[1] * float(scene.atlas.height)) - 1;
    CHECK(int(scene.atlas.rgba[(y * scene.atlas.width + x) * 4 + 1]) == 200);
}
