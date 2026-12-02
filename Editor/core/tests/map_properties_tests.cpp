// The map's properties and strings through the C ABI as a client sends them, read back from the
// store like a client: WorldInfo's mapName (map.world_info.*), the map's map.str entries
// (map.str.*), the name the game's map list shows (worked out like MapCache::addMap), one undo step
// each, saved into the .endmap and opened again, the refusals, the agent server's answers.
#include "agent/readers/store_map_reader.h"
#include "end_editor/editor_core_c.h"
#include "map_file.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_commands.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    MapFile parsed(const std::string& bytes) {
        MapFile map;
        std::string error;
        REQUIRE(parseMap(bytes, map, error));
        return map;
    }

    // The test map (WorldInfo mapName "Test", two start positions) in a made-up game, opened.
    class PropertiesFlow {
      public:
        explicit PropertiesFlow(const std::string& name) :
            gameTemporaryFolder(name), savedTemporaryFolder(name + "-saved") {
            this->folder = this->gameTemporaryFolder.path();
            this->saved = this->savedTemporaryFolder.path();
            writeBig(this->folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
            writeBig(this->folder / "INIZH.big",
                     {{"Data\\INI\\Object\\Test.ini", "Object TestTank\n  Side = America\n  KindOf = VEHICLE\nEnd\n"},
                      {"Data\\INI\\Default\\Object.ini",
                       "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"}});
            this->dbPath = (this->folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("game.open\t" + argument(this->folder));
            this->open("maps/test map/test map.map");
        }

        ~PropertiesFlow() {
            end_editor_shutdown();
        }

        void open(const std::string& path) {
            this->send("map.open\t" + argument(path));
            REQUIRE(this->reader->get<MapRow>(1).state == "ready");
        }

        void send(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            INFO(command);
            REQUIRE(result.empty());
            this->run();
            INFO(this->reader->get<MapEditorRow>(1).note);
            REQUIRE(this->reader->get<MapEditorRow>(1).noteKind != "error");
        }

        // A command refused when it is read: its code and note; when it runs: its note.
        std::string refused(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            this->run();
            const auto editor = this->reader->get<MapEditorRow>(1);
            if (!result.empty()) {
                return result + " " + editor.note;
            }
            if (editor.noteKind != "error") {
                return "";
            }
            const std::string_view prefix = "error: ";
            if (editor.note.substr(0, prefix.size()) == prefix) {
                return editor.note.substr(prefix.size());
            }
            return editor.note;
        }

        void run() {
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
        }

        MapRow map() {
            return this->reader->get<MapRow>(1);
        }

        MapPropertiesRow properties() {
            return this->reader->get<MapPropertiesRow>(1);
        }

        std::vector<MapStringEntryRow> strings() {
            return this->reader->get_all<MapStringEntryRow>(sqlite_orm::order_by(&MapStringEntryRow::position));
        }

        std::string worldInfo(const std::string& key) {
            for (const auto& row: this->reader->get_all<MapWorldInfoRow>()) {
                if (row.key == key) {
                    return row.type + " " + row.value;
                }
            }
            return "";
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<Storage> reader;
    };
}

TEST_CASE("Map properties: mapName and the map list's name, map.str entries, one undo step each") {
    PropertiesFlow flow("end-editor-map-properties");
    // As the map was read: its label has no string anywhere, so the game shows MISSING.
    CHECK(flow.worldInfo("mapName") == "string Test");
    CHECK(flow.worldInfo("weather") == "int 1");
    auto properties = flow.properties();
    CHECK(properties.mapName == "Test");
    CHECK(properties.startPositions == 2);
    CHECK(properties.listName == "MISSING: 'Test' (2)");
    CHECK(properties.listNameSource == "missing");
    CHECK(properties.purple);
    CHECK(flow.strings().empty());
    CHECK_FALSE(flow.map().edited);

    // A label of its own and its text: the list shows the text.
    const auto undoCount = flow.map().undoCount;
    const auto revision = flow.map().propertiesRevision;
    flow.send("map.world_info.set\tmapName\tstring\tMAP:Strait");
    CHECK(flow.map().undoCount == undoCount + 1);
    CHECK(flow.map().propertiesRevision > revision);
    CHECK(flow.map().edited);
    CHECK(flow.properties().mapName == "MAP:Strait");
    CHECK(flow.properties().listName == "MISSING: 'MAP:Strait' (2)");
    flow.send("map.str.set\tMAP:Strait\tStrait of Hormuz");
    CHECK(flow.map().undoCount == undoCount + 2);
    properties = flow.properties();
    CHECK(properties.listName == "Strait of Hormuz (2)");
    CHECK(properties.listNameSource == "map.str");
    auto strings = flow.strings();
    REQUIRE(strings.size() == 1);
    CHECK(strings.front().label == "MAP:Strait");
    CHECK(strings.front().text == "Strait of Hormuz");
    CHECK(strings.front().usedBy == "map name");
    CHECK_FALSE(strings.front().gameLabel);
    CHECK(flow.reader->get<LayerRow>(1).stringsText == "MAP:Strait\n\"Strait of Hormuz\"\nEND\n");

    // Another entry, two lines in one command (the escapes), a label compared without case.
    flow.send("map.str.set\tMAP:Crisis\tCrisis\\nin the strait");
    CHECK(flow.strings().at(1).text == "Crisis\nin the strait");
    flow.send("map.str.set\tmap:crisis\tCrisis!");
    REQUIRE(flow.strings().size() == 2);
    CHECK(flow.strings().at(1).text == "Crisis!");
    CHECK(flow.strings().at(1).label == "MAP:Crisis");
    CHECK(flow.strings().at(1).usedBy.empty());
    // A trigger that names it.
    flow.send("triggers.add\t\tAlarm");
    flow.send("triggers.line.add\tAlarm\tevents/0\tmap.init()");
    flow.send("triggers.line.add\tAlarm\tactions/0\tmessage.all(label(\"MAP:Crisis\"))");
    CHECK(flow.strings().at(1).usedBy == "trigger Alarm");
    flow.send("map.str.delete\tMAP:Crisis");
    CHECK(flow.strings().size() == 1);

    // Refused: before it runs (malformed) and when it runs (what the engine cannot read).
    CHECK(flow.refused("map.world_info.set\tmapName") == "error:missing_argument map.world_info.set: missing argument");
    CHECK(flow.refused("map.world_info.set\tmapName\tint\tx").rfind("error:bad_argument", 0) == 0);
    CHECK(flow.refused("map.world_info.set\tmapName\tint\t7") ==
          "mapName is a string (an ASCII label such as MAP:MyMap)");
    CHECK(flow.refused("map.world_info.set\tmapName\tstring\tMAP:\xD0\x94") ==
          "mapName is a label of plain ASCII letters on one line, such as MAP:MyMap");
    CHECK(flow.refused("map.world_info.unset\tnoSuchKey") == "WorldInfo has no noSuchKey");
    CHECK(flow.refused("map.str.set\tMAP:Two words\tx") ==
          "A label is plain ASCII letters without spaces or quotes, such as MAP:MyMapName");
    CHECK(flow.refused("map.str.set\tEnd\tx") == "END ends an entry in map.str; it cannot be a label");
    CHECK(flow.refused("map.str.set\tMAP:Strait\tStrait of Hormuz") == "map.str has MAP:Strait with this text already");
    CHECK(flow.refused("map.str.delete\tMAP:Nope") == "map.str has no MAP:Nope");
    CHECK(flow.refused("map.str.set") == "error:missing_argument map.str.set: missing argument");

    // Undo goes back through the strings and WorldInfo in the order they were made.
    const auto steps = flow.map().undoCount;
    flow.send("map.undo");  // the delete
    CHECK(flow.strings().size() == 2);
    flow.send("map.redo");
    CHECK(flow.strings().size() == 1);
    for (int step = steps; step > undoCount + 1; --step) {
        flow.send("map.undo");
    }
    CHECK(flow.properties().mapName == "MAP:Strait");
    CHECK(flow.strings().empty());
    flow.send("map.undo");
    CHECK(flow.properties().mapName == "Test");
    CHECK(flow.properties().listName == "MISSING: 'Test' (2)");
    CHECK_FALSE(flow.map().edited);
    flow.send("map.redo");
    CHECK(flow.properties().mapName == "MAP:Strait");

    // Without a mapName the list shows the file name.
    flow.send("map.world_info.unset\tmapName");
    CHECK(flow.worldInfo("mapName").empty());
    CHECK(flow.properties().listName == "test map.map (2)");
    CHECK(flow.properties().listNameSource == "file");
    CHECK_FALSE(flow.properties().purple);
}

TEST_CASE("Map properties: saved into the .endmap, opened again; undone back, saved byte for byte") {
    PropertiesFlow flow("end-editor-map-properties-save");
    const auto plain = flow.saved / "plain.endmap";
    flow.send("map.save\t" + argument(plain));

    flow.send("map.world_info.set\tmapName\tstring\tMAP:HormuzPlaytest");
    flow.send("map.world_info.set\tcompression\tint\t0");
    flow.send("map.str.set\tMAP:HormuzPlaytest\tHormuz Playtest");
    const auto named = flow.saved / "named.endmap";
    flow.send("map.save\t" + argument(named));
    CHECK(flow.properties().listName == "Hormuz Playtest (2)");

    // The EA map inside: its WorldInfo chunk written again, the other chunks as they were.
    const auto map = parsed(endMapChunks(named));
    const auto* mapName = findDictValue(map.worldInfo, "mapName");
    REQUIRE(mapName);
    CHECK(mapName->text() == "MAP:HormuzPlaytest");
    REQUIRE(findDictValue(map.worldInfo, "compression"));
    CHECK(*findDictValue(map.worldInfo, "compression")->integer() == 0);
    CHECK(*findDictValue(map.worldInfo, "weather")->integer() == 1);
    CHECK(map.chunkNames == parsed(endMapChunks(plain)).chunkNames);
    const auto content = endMapContent(named);
    REQUIRE(content.mapStrings.size() == 1);
    CHECK(content.mapStrings.front().label == "MAP:HormuzPlaytest");
    CHECK(content.mapStrings.front().text == "Hormuz Playtest");

    // Opened again: the same name and strings, nothing edited.
    flow.open(named.string());
    CHECK(flow.properties().mapName == "MAP:HormuzPlaytest");
    CHECK(flow.properties().listName == "Hormuz Playtest (2)");
    CHECK(flow.strings().size() == 1);
    CHECK_FALSE(flow.map().edited);

    // Undone back to the map as it was read: the same file as the plain save.
    flow.open("maps/test map/test map.map");
    flow.send("map.world_info.set\tmapName\tstring\tMAP:Other");
    flow.send("map.undo");
    const auto again = flow.saved / "again.endmap";
    flow.send("map.save\t" + argument(again));
    CHECK(readFile(again) == readFile(plain));

    // The agent server's answers.
    flow.open(named.string());
    agent::StoreMapReader storeMapReader(*flow.reader);
    const auto mapProperties = storeMapReader.mapProperties();
    REQUIRE(mapProperties);
    CHECK(mapProperties->mapName == "MAP:HormuzPlaytest");
    CHECK(mapProperties->listName == "Hormuz Playtest (2)");
    CHECK(mapProperties->listNameSource == "map.str");
    CHECK(mapProperties->worldInfo.front() == agent::WorldInfoValue{"mapName", "string", "MAP:HormuzPlaytest"});
    const auto mapStrings = storeMapReader.mapStrings();
    REQUIRE(mapStrings.size() == 1);
    CHECK(mapStrings.front() == agent::MapString{"MAP:HormuzPlaytest", "Hormuz Playtest", false, "map name"});

    // The "?" help of the terms the UI shows.
    for (const auto* term: {"world_info", "map_name", "list_name", "map_str", "run_order"}) {
        using namespace sqlite_orm;
        INFO(term);
        CHECK(flow.reader->count<EditorTermRow>(where(c(&EditorTermRow::term) == std::string(term))) == 1);
    }
}
