// A new map (END-TERRAIN-EDITOR-DESIGN.md, phase T1): the chunk writer, GameData.ini's defaults, the
// commands read once, the map's bytes (every chunk of 1.9, read back with no warnings), and map.new,
// map.start and map.starts through the C ABI as a client (or the agent server) sends them.
#include "data_chunk.h"
#include "data_chunk_writer.h"
#include "end_editor/editor_core_c.h"
#include "map_document.h"
#include "map_file.h"
#include "new_map/game_data_reader.h"
#include "new_map/new_map_builder.h"
#include "new_map/new_map_command_parser.h"
#include "new_map/new_map_size.h"
#include "new_map/start_position_ring.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_commands.h"
#include "test_map_writer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <optional>

using namespace end_editor;
using namespace end_editor_tests;
using Catch::Approx;

namespace {
    // GameData.ini's lines a new map reads (Zero Hour's values for the afternoon), and what the tests check.
    constexpr const char* gameDataText = "GameData\n"
                                         "  WaterPositionZ = 7.0\n"
                                         "  TimeOfDay = AFTERNOON\n"
                                         "  Weather = NORMAL\n"
                                         "  TerrainLightingAfternoonAmbient = R:56 G:52 B:44\n"
                                         "  TerrainLightingAfternoonDiffuse = R:255 G:255 B:255\n"
                                         "  TerrainLightingAfternoonLightPos = X:-0.81 Y:0.38 Z:-0.45\n"
                                         "  TerrainObjectsLightingAfternoonDiffuse2 = R:60 G:60 B:80 ; a comment\n"
                                         "  TerrainLightingNightLightPos3 = X:0.5 Y:0 Z:-1\n"
                                         "End\n";

    std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    std::vector<std::uint8_t> solid(std::size_t count, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        std::vector<std::uint8_t> bgra;
        bgra.reserve(count * 4);
        for (std::size_t i = 0; i < count; ++i) {
            bgra.insert(bgra.end(), {b, g, r, 255});
        }
        return bgra;
    }

    NewMapGameData gameData(int tilesPerSide = 2) {
        NewMapGameData newMapGameData;
        GameDataReader().readText(gameDataText, newMapGameData.gameDataDefaults);
        newMapGameData.factions = {Faction{"FactionAmerica", "America"}, Faction{"FactionChina", "China"}};
        newMapGameData.textureClass = MapTextureClass{0, tilesPerSide * tilesPerSide, tilesPerSide, 0, "TestSand"};
        newMapGameData.mapNameLabel = "MAP:TestNew";
        return newMapGameData;
    }

    NewMap newMap(int startPositions = 4) {
        return NewMap{"Test New", 40, 30, 6, 10, "TestSand", startPositions, false};
    }

    MapFile parsed(const std::string& bytes) {
        MapFile map;
        std::string error;
        REQUIRE(parseMap(bytes, map, error));
        return map;
    }

    std::string text(const Dict& dict, std::string_view key) {
        const auto* value = findDictValue(dict, key);
        return value ? value->toString() : "<none>";
    }

    // A game folder with Terrain.ini (a type of a 128 x 128 image: 2 x 2 tiles, one of a missing image, one
    // too small), GameData.ini and PlayerTemplate.ini, a user Maps folder, the core opened through the C ABI.
    class NewMapFlow {
      public:
        explicit NewMapFlow(const std::string& name) : gameTemporaryFolder(name), userTemporaryFolder(name + "-user") {
            const auto& folder = this->gameTemporaryFolder.path();
            this->userMaps = this->userTemporaryFolder.path() / "Maps";
            std::filesystem::create_directories(this->userMaps);
            writeBig(folder / "INIZH.big",
                     {{"Data\\INI\\Object\\Rocks.ini", "Object TestRock\nEnd\n"},
                      {"Data\\INI\\Default\\Terrain.ini",
                       "Terrain DefaultTerrain\n  Texture = NoTexture.tga\n  Class = NONE\n"
                       "  RestrictConstruction = No\nEnd\n"},
                      {"Data\\INI\\Terrain.ini",
                       "Terrain TestMissing\n  Texture = TMissing.tga\n  Class = GRASS\nEnd\n"
                       "Terrain TestSand\n  Texture = TSand01a.tga\n  Class = DESERT_1\nEnd\n"
                       "Terrain TestConcrete\n  Texture = TConc.tga\n  Class = CONCRETE\n  RestrictConstruction = Yes\n"
                       "End\n"
                       "Terrain TestTiny\n  Texture = TTiny.tga\nEnd\n"},
                      {"Data\\INI\\Default\\GameData.ini", "GameData\n  MapName = NoName.map\nEnd\n"},
                      {"Data\\INI\\GameData.ini", gameDataText},
                      {"Data\\INI\\PlayerTemplate.ini",
                       "PlayerTemplate FactionCivilian\n  Side = Civilian\n  PlayableSide = No\nEnd\n"
                       "PlayerTemplate FactionAmerica\n  Side = America\n  PlayableSide = Yes\nEnd\n"
                       "PlayerTemplate FactionChina\n  Side = China\n  PlayableSide = Yes\nEnd\n"}});
            writeBig(folder / "TerrainZH.big",
                     {{"Art\\Terrain\\TSand01a.tga", tga(128, 128, solid(128 * 128, 200, 180, 120))},
                      {"Art\\Terrain\\TConc.tga", tga(64, 64, solid(64 * 64, 128, 128, 128))},
                      {"Art\\Terrain\\TTiny.tga", tga(32, 32, solid(32 * 32, 10, 10, 10))}});
            this->dbPath = (folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("maps.user\t" + argument(this->userMaps));
            this->send("game.open\t" + argument(folder));
        }

        ~NewMapFlow() {
            end_editor_shutdown();
        }

        void send(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            INFO(command);
            REQUIRE(result.empty());
            this->run();
        }

        std::string refused(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            this->run();
            return result;
        }

        void run() {
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
        }

        MapEditorRow editor() {
            return this->reader->get<MapEditorRow>(1);
        }

        std::vector<MapPlayerRow> players() {
            return this->reader->get_all<MapPlayerRow>(sqlite_orm::order_by(&MapPlayerRow::id));
        }

        // The start waypoints in the store: number -> (x, y).
        std::map<int, std::pair<float, float>> starts() {
            std::map<int, std::pair<float, float>> result;
            for (const auto& row: this->reader->get_all<MapObjectRow>()) {
                if (row.start != 0) {
                    result[row.start] = {row.x, row.y};
                }
            }
            return result;
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder userTemporaryFolder;
        std::filesystem::path userMaps;
        std::string dbPath;
        std::optional<decltype(makeStorage(""))> reader;
    };
}

TEST_CASE("New map: DataChunkWriter writes what DataChunkReader reads") {
    DataChunkWriter writer;
    writer.openChunk("Outer", 3);
    writer.writeInt(-5);
    writer.writeReal(1.5f);
    writer.writeByte(7);
    writer.writeAsciiString("ascii");
    writer.writeUnicodeString("\xD0\x94x");
    writer.openChunk("Inner", 1);
    writer.writeDict({DictValue{"flag", true},
                      DictValue{"number", std::int32_t(42)},
                      DictValue{"real", 2.5f},
                      DictValue{"name", AsciiText{"value"}},
                      DictValue{"wide", UnicodeText{"wide"}}});
    writer.closeChunk();
    writer.closeChunk();
    const auto file = writer.file();
    CHECK(file.substr(0, 4) == "CkMp");

    DataChunkReader reader(file);
    DataChunkReader::Chunk outer;
    REQUIRE(reader.openChunk(outer));
    CHECK(outer.name == "Outer");
    CHECK(outer.version == 3);
    CHECK(reader.readInt() == -5);
    CHECK(reader.readReal() == 1.5f);
    CHECK(reader.readByte() == 7);
    CHECK(reader.readAsciiString() == "ascii");
    CHECK(reader.readUnicodeString() == "\xD0\x94x");
    DataChunkReader::Chunk inner;
    REQUIRE(reader.openChunk(inner));
    CHECK(inner.name == "Inner");
    const auto dict = reader.readDict();
    CHECK(dict == Dict{DictValue{"flag", true},
                       DictValue{"number", std::int32_t(42)},
                       DictValue{"real", 2.5f},
                       DictValue{"name", AsciiText{"value"}},
                       DictValue{"wide", UnicodeText{"wide"}}});
    reader.closeChunk();
    CHECK(reader.atEndOfChunk());
    reader.closeChunk();
    CHECK_FALSE(reader.openChunk(outer));
    // The names in the order they were first used, keys too.
    CHECK(reader.nameTable().at(1) == "Outer");
    CHECK(reader.nameTable().at(2) == "Inner");
    CHECK(reader.nameTable().at(3) == "flag");
}

TEST_CASE("New map: GameData.ini's defaults are read like the engine reads them") {
    GameDataDefaults gameDataDefaults;
    GameDataReader().readText(gameDataText, gameDataDefaults);
    CHECK(gameDataDefaults.waterPositionZ == 7.0f);
    CHECK(gameDataDefaults.timeOfDay == 2);
    CHECK(gameDataDefaults.weather == 0);
    const auto& afternoon = gameDataDefaults.terrainLights.at(1).at(0);
    CHECK(afternoon.ambient.at(0) == Approx(56 / 255.0f));
    CHECK(afternoon.ambient.at(2) == Approx(44 / 255.0f));
    CHECK(afternoon.diffuse == std::array<float, 3>{1, 1, 1});
    CHECK(afternoon.direction == std::array<float, 3>{-0.81f, 0.38f, -0.45f});
    CHECK(gameDataDefaults.objectLights.at(1).at(1).diffuse.at(2) == Approx(80 / 255.0f));
    CHECK(gameDataDefaults.terrainLights.at(3).at(2).direction == std::array<float, 3>{0.5f, 0, -1});
    // A light the file does not give: black, pointing down (GlobalData's constructor).
    CHECK(gameDataDefaults.terrainLights.at(0).at(0) == MapLight{});
    GameDataReader().readText("GameData\n  TimeOfDay = NIGHT\n  Weather = SNOWY\nEnd\n", gameDataDefaults);
    CHECK(gameDataDefaults.timeOfDay == 4);
    CHECK(gameDataDefaults.weather == 1);
    CHECK(gameDataDefaults.waterPositionZ == 7.0f);  // a later file changes only what it names
}

TEST_CASE("New map: the commands are read once, refused when malformed") {
    auto parsedCommand = commands::parse("map.new\tStrait of Hormuz\t480\t400\t60\t12.5\tBeachSand\t2");
    REQUIRE(std::holds_alternative<commands::Command>(parsedCommand));
    CHECK(std::get<NewMap>(std::get<commands::Command>(parsedCommand)) ==
          NewMap{"Strait of Hormuz", 480, 400, 60, 12.5f, "BeachSand", 2, false});
    parsedCommand = commands::parse("map.new\tX\t10\t10\t0\t0\tSand\t8\treplace");
    CHECK(std::get<NewMap>(std::get<commands::Command>(parsedCommand)).replace);
    const auto error = [](std::string_view command) {
        const auto result = commands::parse(command);
        REQUIRE(std::holds_alternative<commands::Error>(result));
        return std::get<commands::Error>(result);
    };
    CHECK(error("map.new\tX\t10\t10\t0\t0\tSand").code == "error:missing_argument");
    CHECK(error("map.new\t \t10\t10\t0\t0\tSand\t2").code == "error:missing_argument");
    CHECK(error("map.new\ta/b\t10\t10\t0\t0\tSand\t2").code == "error:bad_argument");
    CHECK(error("map.new\tX\t0\t10\t0\t0\tSand\t2").code == "error:bad_argument");
    CHECK(error("map.new\tX\t10\t10\t-1\t0\tSand\t2").code == "error:bad_argument");
    CHECK(error("map.new\tX\t10.5\t10\t0\t0\tSand\t2").code == "error:bad_argument");
    CHECK(error("map.new\tX\t10\t10\t0\t160\tSand\t2").code == "error:bad_argument");
    CHECK(error("map.new\tX\t10\t10\t0\t0\tSand\t1").note.find("2 to 8") != std::string::npos);
    CHECK(error("map.new\tX\t10\t10\t0\t0\tSand\t9").code == "error:bad_argument");
    CHECK(error("map.new\tX\t10\t10\t0\t0\tSand\t2\tplease").code == "error:bad_argument");
    // The engine's limits: 1000 + 2 x 1600 samples per side is over MAX_MAP_AREA.
    CHECK(error("map.new\tX\t1000\t1000\t1600\t0\tSand\t2").note.find("4096 x 4096") != std::string::npos);
    // The largest new map is 1024 x 1024 cells (decision 7), the border on top; one cell more is refused.
    CHECK(std::get<NewMap>(std::get<commands::Command>(commands::parse("map.new\tX\t1024\t1024\t30\t0\tSand\t2")))
              .width == 1024);
    CHECK(std::get<NewMap>(std::get<commands::Command>(commands::parse("map.new\tX\t1024\t1024\t200\t0\tSand\t2")))
              .border == 200);
    for (const auto command: {"map.new\tX\t1025\t1024\t30\t0\tSand\t2", "map.new\tX\t1024\t1025\t0\t0\tSand\t2"}) {
        const auto tooBig = error(command);
        CHECK(tooBig.code == "error:bad_argument");
        CHECK(tooBig.note.find("at most 1024 x 1024 cells") != std::string::npos);
        CHECK(tooBig.note.find("border") != std::string::npos);
    }

    const auto startPositionEdit = [](std::string_view command) {
        return std::get<StartPositionEdit>(
            std::get<commands::Edit>(std::get<commands::Command>(commands::parse(command))));
    };
    CHECK(startPositionEdit("map.start\t3\t120.5,80") ==
          StartPositionEdit{SetStartPosition{3, PolygonPoint{120.5f, 80}}});
    CHECK(startPositionEdit("map.starts\t0") == StartPositionEdit{SetStartPositionCount{0}});
    CHECK(error("map.start\t9\t1,1").code == "error:bad_argument");
    CHECK(error("map.start\t1\t1;1").code == "error:bad_argument");
    CHECK(error("map.start\t1").code == "error:missing_argument");
    CHECK(error("map.starts\t9").code == "error:bad_argument");
}

TEST_CASE("New map: the largest size and the .endmap transfer limit") {
    const NewMapSize newMapSize;
    CHECK(newMapSize.terrainBytes(100, 100, 30) == 160 * 160 * 9 + 160 * 20);
    constexpr auto largest = NewMapSize::maximumPlayableSide;
    CHECK(largest == 1024);
    // Far bigger than any shipped map (710 x 710 samples with the border).
    CHECK(largest + 60 > 710);
    // The largest new map with WorldBuilder's border of 30 stays under the 16 MB the game sends; with a border
    // up to 160 too, with 161 or more (shipped maps have up to 200) its .endmap would pass it.
    const auto underTransferLimit = [&newMapSize](std::int32_t border) {
        return newMapSize.terrainBytes(largest, largest, border) + NewMapSize::otherBytes <= NewMapSize::transferLimit;
    };
    CHECK(underTransferLimit(30));
    CHECK(underTransferLimit(160));
    CHECK_FALSE(underTransferLimit(161));
    CHECK_FALSE(newMapSize.engineAllows(4096, 4097, 0));  // MAX_MAP_AREA
    CHECK(newMapSize.engineAllows(4096, 4096, 0));
    CHECK_FALSE(newMapSize.engineAllows(0, 10, 0));
}

TEST_CASE("New map: the start positions' ring") {
    const StartPositionRing startPositionRing;
    const std::array<float, 4> playable{0, 0, 1000, 600};
    // Two face each other: south west and north east.
    CHECK(startPositionRing.position(1, 2, playable) == PolygonPoint{253, 152});
    CHECK(startPositionRing.position(2, 2, playable) == PolygonPoint{747, 448});
    // Four: south west, north west, north east, south east (clockwise).
    CHECK(startPositionRing.position(2, 4, playable) == PolygonPoint{253, 448});
    CHECK(startPositionRing.position(4, 4, playable) == PolygonPoint{747, 152});
    for (int count = 2; count <= 8; ++count) {
        for (int start = 1; start <= count; ++start) {
            const auto at = startPositionRing.position(start, count, playable);
            CHECK(at.x > 0);
            CHECK(at.x < 1000);
            CHECK(at.y > 0);
            CHECK(at.y < 600);
        }
    }
}

TEST_CASE("New map: every chunk of a new multiplayer map, read back with no warnings") {
    std::string error;
    const auto bytes = NewMapBuilder().build(newMap(4), gameData(), error);
    REQUIRE(error.empty());
    const auto map = parsed(bytes);
    CHECK(map.warnings.empty());
    // WorldBuilder's chunks in its order (WorldHeightMapEdit::saveToFile, CWorldBuilderDoc::Serialize).
    CHECK(map.chunkNames == std::vector<std::string>{"HeightMapData",
                                                     "BlendTileData",
                                                     "WorldInfo",
                                                     "SidesList",
                                                     "ObjectsList",
                                                     "PolygonTriggers",
                                                     "GlobalLighting",
                                                     "WaypointsList"});
    std::vector<std::pair<std::string, int>> versions;
    for (const auto& chunk: map.chunks) {
        versions.emplace_back(chunk.name, chunk.version);
    }
    CHECK(versions == std::vector<std::pair<std::string, int>>{{"HeightMapData", 4},
                                                               {"BlendTileData", 8},
                                                               {"WorldInfo", 1},
                                                               {"SidesList", 3},
                                                               {"ObjectsList", 3},
                                                               {"PolygonTriggers", 4},
                                                               {"GlobalLighting", 3},
                                                               {"WaypointsList", 1}});

    // HeightMapData: 40 x 30 cells and a border of 6 on every side, every sample at 16 steps (10 units).
    const auto& terrain = map.terrain;
    CHECK(terrain.width == 52);
    CHECK(terrain.height == 42);
    CHECK(terrain.border == 6);
    CHECK(terrain.boundaries == std::vector<TerrainBoundary>{{40, 30}});
    CHECK(terrain.heights.size() == 52 * 42);
    CHECK(std::all_of(terrain.heights.begin(), terrain.heights.end(), [](std::uint8_t height) {
        return height == 16;
    }));
    // BlendTileData: one texture class of 2 x 2 tiles, each cell its quarter of a tile (getTileNdxForClass).
    REQUIRE(terrain.textureClasses.size() == 1);
    CHECK(terrain.textureClasses.at(0) == MapTextureClass{0, 4, 2, 0, "TestSand"});
    CHECK(terrain.bitmapTileCount == 4);
    CHECK(terrain.blendTiles.size() == 1);
    CHECK(terrain.cliffInfos.size() == 1);
    CHECK(terrain.tileIndexes.at(0) == 0);  // tile 0, its south west quarter
    CHECK(terrain.tileIndexes.at(1) == 1);  // tile 0, east half
    CHECK(terrain.tileIndexes.at(2) == (1 << 2));  // tile 1
    CHECK(terrain.tileIndexes.at(std::size_t(52 * 3 + 5)) ==
          (2 << 2 | 2 | 1));  // tile 2 (x / 2 = 2 wraps to 0), north east
    CHECK(std::all_of(terrain.blendTileIndexes.begin(), terrain.blendTileIndexes.end(), [](std::int16_t index) {
        return index == 0;
    }));
    CHECK(std::all_of(terrain.cellCliffState.begin(), terrain.cellCliffState.end(), [](std::uint8_t bits) {
        return bits == 0;
    }));  // flat: passable everywhere
    CHECK(terrain.cellCliffState.size() == std::size_t((52 + 7) / 8 * 42));

    // WorldInfo: the name's label and GameData's weather.
    CHECK(text(map.worldInfo, "mapName") == "MAP:TestNew");
    CHECK(text(map.worldInfo, "weather") == "0");

    // SidesList: neutral, PlyrCivilian, a Skirmish side per playable faction, each with its default team.
    std::vector<std::string> sides;
    for (const auto& side: map.sides) {
        sides.push_back(text(side.player, "playerName") + "/" + text(side.player, "playerFaction") + "/" +
                        text(side.player, "playerIsHuman"));
    }
    CHECK(sides == std::vector<std::string>{"/"
                                            "/false",
                                            "PlyrCivilian/FactionCivilian/false",
                                            "SkirmishAmerica/FactionAmerica/false",
                                            "SkirmishChina/FactionChina/false"});
    std::vector<std::string> teams;
    for (const auto& team: map.teams) {
        teams.push_back(text(team, "teamName") + "/" + text(team, "teamOwner") + "/" + text(team, "teamIsSingleton"));
    }
    CHECK(teams == std::vector<std::string>{"team//true",
                                            "teamPlyrCivilian/PlyrCivilian/true",
                                            "teamSkirmishAmerica/SkirmishAmerica/true",
                                            "teamSkirmishChina/SkirmishChina/true"});
    CHECK(map.scripts.lists.size() == 4);

    // The start waypoints 1..4, on the playable area, and nothing else.
    CHECK(mapStartPositions(map) == 4);
    REQUIRE(map.objects.size() == 4);
    for (std::size_t index = 0; index < 4; ++index) {
        const auto& object = map.objects.at(index);
        CHECK(object.templateName == waypointTemplate);
        CHECK(text(object.properties, "waypointName") == "Player_" + std::to_string(index + 1) + "_Start");
        CHECK(text(object.properties, "waypointID") == std::to_string(index + 1));
        CHECK(object.x > 0);
        CHECK(object.x < 400);
        CHECK(object.y > 0);
        CHECK(object.y < 300);
    }

    // The Default Water over the whole map, the border too, at WaterPositionZ.
    REQUIRE(map.polygons.size() == 1);
    const auto& water = map.polygons.at(0);
    CHECK(water.name == "Default Water");
    CHECK(water.water);
    CHECK_FALSE(water.river);
    CHECK(water.points ==
          std::vector<std::array<std::int32_t, 3>>{{-60, -60, 7}, {460, -60, 7}, {460, 360, 7}, {-60, 360, 7}});

    // GlobalLighting: GameData's time of day and lights, W3DShadowManager's shadow color.
    CHECK(map.hasLighting);
    CHECK(map.lighting.timeOfDay == 2);
    CHECK(map.lighting.terrain.at(1).diffuse == std::array<float, 3>{1, 1, 1});
    CHECK(map.lighting.terrain.at(1).direction == std::array<float, 3>{-0.81f, 0.38f, -0.45f});
    CHECK(map.lighting.shadowColor == 0x7FA0A0A0u);
    CHECK(map.waypointLinks.empty());

    // The same settings give the same bytes (a script that makes a map is reproducible).
    CHECK(NewMapBuilder().build(newMap(4), gameData(), error) == bytes);
}

TEST_CASE("Flow: map.new writes the new map into the user Maps folder and opens it") {
    NewMapFlow flow("new-map-flow");
    // What the New Map sheet starts with, and the textures it offers.
    const auto newMapRow = flow.reader->get<NewMapRow>(1);
    CHECK(newMapRow.width == 100);
    CHECK(newMapRow.border == 30);
    CHECK(newMapRow.baseHeight == 10);
    CHECK(newMapRow.texture == "TestSand");  // the first type whose image the game has
    CHECK(newMapRow.waterHeight == 7);
    CHECK(newMapRow.sides == 4);
    CHECK(newMapRow.largestSide == 1024);
    CHECK(newMapRow.sizePresets == "100,150,200,250,300,400,500,600,800,1000,1024");
    const auto textures = flow.reader->get_all<TerrainTextureRow>(sqlite_orm::order_by(&TerrainTextureRow::id));
    REQUIRE(textures.size() == 4);
    CHECK(textures.at(0).name == "TestMissing");
    CHECK_FALSE(textures.at(0).available);
    CHECK(textures.at(1).available);
    CHECK(textures.at(1).terrainClass == "DESERT_1");
    CHECK(textures.at(2).restrictConstruction);
    CHECK(textures.at(3).terrainClass == "NONE");  // DefaultTerrain's
    CHECK_FALSE(textures.at(3).available);  // smaller than one tile
    using namespace sqlite_orm;
    CHECK(flow.reader->count<EditorTermRow>(where(c(&EditorTermRow::subject) == "new_map")) == 8);

    flow.send("map.new\tTest New\t40\t30\t6\t10\ttestsand\t4");
    const auto target = flow.userMaps / "Test New" / "Test New.endmap";
    REQUIRE(std::filesystem::exists(target));
    auto mapRow = flow.reader->get<MapRow>(1);
    CHECK(mapRow.state == "ready");
    CHECK(mapRow.path == target.string());
    CHECK(mapRow.savedPath == target.string());
    CHECK_FALSE(mapRow.edited);
    CHECK(mapRow.undoCount == 0);
    CHECK(mapRow.width == 52);
    CHECK(flow.editor().note ==
          "New map Test New: 40 x 30 cells, border 6, 4 start positions, saved as " + target.string());
    CHECK(flow.editor().noteKind == "info");
    // The game's map list name: the map.str string of mapName, with the start positions.
    const auto properties = flow.reader->get<MapPropertiesRow>(1);
    CHECK(properties.mapName == "MAP:TestNew");
    CHECK(properties.listName == "Test New (4)");
    CHECK(properties.startPositions == 4);
    std::vector<std::string> owners;
    for (const auto& player: flow.players()) {
        owners.push_back(player.team);
    }
    CHECK(owners == std::vector<std::string>{"team",
                                             "teamPlyrCivilian",
                                             "teamSkirmishAmerica",
                                             "teamSkirmishChina",
                                             "teamStart1",
                                             "teamStart2",
                                             "teamStart3",
                                             "teamStart4"});
    CHECK(flow.starts().size() == 4);
    // The water areas: the Default Water.
    CHECK(flow.reader->count<MapPolygonRow>(where(c(&MapPolygonRow::name) == "Default Water")) == 1);
    // In the list of the user's maps.
    CHECK(flow.reader->count<MapListRow>(where(c(&MapListRow::path) == target.string())) == 1);

    // The file: the new map's chunks as the builder makes them, with its name in map.str and its preview.
    const auto content = endMapContent(target);
    const auto chunks = std::string(content.mapChunks.bytes.begin(), content.mapChunks.bytes.end());
    auto settings = newMap(4);
    std::string error;
    CHECK(chunks == NewMapBuilder().build(settings, gameData(), error));
    REQUIRE(content.mapStrings.size() == 1);
    CHECK(content.mapStrings.at(0).label == "MAP:TestNew");
    CHECK(content.mapFiles.size() == 1);  // preview.tga
    const auto file = readFile(target);
    CHECK(std::int64_t(file.size()) <= NewMapSize::transferLimit);

    // Opened again: the same map, no warning.
    flow.send("map.open\t" + argument(target));
    CHECK(flow.reader->get<MapRow>(1).state == "ready");
    CHECK(flow.reader->count<MapWarningRow>() == 0);
    CHECK(flow.reader->get<MapPropertiesRow>(1).listName == "Test New (4)");

    // Refusals: a name in use (unless replace), a texture Terrain.ini does not have, one without its image.
    CHECK(flow.refused("map.new\tTest New\t40\t30\t6\t10\tTestSand\t2") == "error:map_exists");
    CHECK(flow.editor().note.find("replace") != std::string::npos);
    CHECK(flow.refused("map.new\tOther\t40\t30\t6\t10\tNoSuchType\t2") == "error:unknown_texture");
    CHECK(flow.refused("map.new\tOther\t40\t30\t6\t10\tTestMissing\t2").empty());
    CHECK(flow.reader->get<MapRow>(1).state == "error");
    CHECK(flow.editor().noteKind == "error");
    CHECK_FALSE(std::filesystem::exists(flow.userMaps / "Other"));
    flow.send("map.new\tTest New\t20\t20\t2\t0\tTestConcrete\t2\treplace");
    CHECK(flow.reader->get<MapRow>(1).state == "ready");
    CHECK(flow.reader->get<MapRow>(1).width == 24);
    CHECK(flow.reader->get<MapPropertiesRow>(1).listName == "Test New (2)");
}

TEST_CASE("Flow: start positions are moved, added and removed, one undo step each; fewer than two warn") {
    NewMapFlow flow("new-map-starts");
    flow.send("map.new\tStarts\t40\t30\t6\t10\tTestSand\t4");
    const auto before = flow.starts();
    REQUIRE(before.size() == 4);

    flow.send("map.start\t2\t100,200");
    auto starts = flow.starts();
    CHECK(starts.at(2) == std::pair<float, float>{100, 200});
    CHECK(flow.editor().note == "Start position 2 (Player_2_Start) moved to 100, 200");
    CHECK(flow.reader->get<MapRow>(1).undoCount == 1);
    CHECK(flow.reader->get<MapRow>(1).edited);

    // The next number is placed; a gap and a point off the playable area are refused.
    flow.send("map.start\t5\t50,50");
    CHECK(flow.starts().size() == 5);
    CHECK(flow.reader->get<MapPropertiesRow>(1).listName == "Starts (5)");
    CHECK(flow.players().back().team == "teamStart5");
    flow.send("map.start\t7\t60,60");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.editor().note.find("the next one is 6") != std::string::npos);
    flow.send("map.start\t1\t401,10");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.starts().size() == 5);

    // map.starts: fewer removes the highest, more places them on the ring.
    flow.send("map.starts\t2");
    CHECK(flow.starts().size() == 2);
    CHECK(flow.reader->get<MapPropertiesRow>(1).startPositions == 2);
    CHECK(flow.players().back().team == "teamStart2");
    flow.send("map.undo");
    CHECK(flow.starts().size() == 5);
    CHECK(flow.players().back().team == "teamStart5");
    flow.send("map.undo");
    flow.send("map.undo");
    CHECK(flow.starts() == before);

    // One start position: Save and Play warn (not in the multiplayer lists).
    flow.send("map.starts\t1");
    CHECK(flow.reader->get<MapPropertiesRow>(1).listName == "Starts");
    flow.send("map.save_as\tStarts\treplace");
    CHECK(flow.editor().noteKind == "warning");
    CHECK(flow.editor().note.find("Warning: 1 start position ") != std::string::npos);
    CHECK(flow.editor().note.find("not in the game's skirmish and multiplayer lists") != std::string::npos);
    flow.send("map.starts\t2");
    flow.send("map.save_as\tStarts\treplace");
    CHECK(flow.editor().noteKind == "info");

    // The Default Water is a water area like any: the water tool's commands change it.
    flow.send("water.height\tDefault Water\t12");
    using namespace sqlite_orm;
    const auto water = flow.reader->get_all<MapPolygonRow>(where(c(&MapPolygonRow::name) == "Default Water"));
    REQUIRE(water.size() == 1);
    for (const auto& point:
         flow.reader->get_all<MapPolygonPointRow>(where(c(&MapPolygonPointRow::triggerId) == water.at(0).triggerId))) {
        CHECK(point.z == 12);
    }
}
