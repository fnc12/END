// The map's strings through the C ABI as a client sends them, read back from the store like a client:
// the map's map.str entries (map.str.*), one undo step each, saved into the .endmap and opened again,
// the refusals, the agent server's answers.
#include "agent/readers/store_map_reader.h"
#include "end_editor/editor_core_c.h"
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
    // The test map in a made-up game, opened.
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

        std::vector<MapStringEntryRow> strings() {
            return this->reader->get_all<MapStringEntryRow>(sqlite_orm::order_by(&MapStringEntryRow::position));
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<Storage> reader;
    };
}

TEST_CASE("Map strings: map.str entries added, changed, deleted, one undo step each; saved and read back") {
    PropertiesFlow flow("end-editor-map-strings");
    CHECK(flow.strings().empty());
    const auto undoCount = flow.map().undoCount;
    const auto revision = flow.map().propertiesRevision;
    flow.send("map.str.set\tMAP:Strait\tStrait of Hormuz");
    CHECK(flow.map().undoCount == undoCount + 1);
    CHECK(flow.map().propertiesRevision > revision);
    CHECK(flow.map().edited);
    auto strings = flow.strings();
    REQUIRE(strings.size() == 1);
    CHECK(strings.front().label == "MAP:Strait");
    CHECK(strings.front().text == "Strait of Hormuz");
    CHECK(strings.front().usedBy.empty());
    CHECK_FALSE(strings.front().gameLabel);
    CHECK(flow.reader->get<LayerRow>(1).stringsText == "MAP:Strait\n\"Strait of Hormuz\"\nEND\n");

    // Another entry, two lines in one command (the escapes), a label compared without case.
    flow.send("map.str.set\tMAP:Crisis\tCrisis\\nin the strait");
    CHECK(flow.strings().at(1).text == "Crisis\nin the strait");
    flow.send("map.str.set\tmap:crisis\tCrisis!");
    REQUIRE(flow.strings().size() == 2);
    CHECK(flow.strings().at(1).text == "Crisis!");
    CHECK(flow.strings().at(1).label == "MAP:Crisis");
    // A trigger that names it.
    flow.send("triggers.add\t\tAlarm");
    flow.send("triggers.line.add\tAlarm\tevents/0\tmap.init()");
    flow.send("triggers.line.add\tAlarm\tactions/0\tmessage.all(label(\"MAP:Crisis\"))");
    CHECK(flow.strings().at(1).usedBy == "trigger Alarm");
    flow.send("map.str.delete\tMAP:Crisis");
    CHECK(flow.strings().size() == 1);

    // Refused: before it runs (malformed) and when it runs (what the engine cannot read).
    CHECK(flow.refused("map.str.set\tMAP:Two words\tx") ==
          "A label is plain ASCII letters without spaces or quotes, such as MAP:MyMapName");
    CHECK(flow.refused("map.str.set\tEnd\tx") == "END ends an entry in map.str; it cannot be a label");
    CHECK(flow.refused("map.str.set\tMAP:Strait\tStrait of Hormuz") == "map.str has MAP:Strait with this text already");
    CHECK(flow.refused("map.str.delete\tMAP:Nope") == "map.str has no MAP:Nope");
    CHECK(flow.refused("map.str.set") == "error:missing_argument map.str.set: missing argument");

    // Undo goes back through the strings in the order they were made.
    flow.send("map.undo");  // the delete
    CHECK(flow.strings().size() == 2);
    flow.send("map.redo");
    CHECK(flow.strings().size() == 1);

    // Saved into the .endmap and opened again.
    const auto saved = flow.saved / "strings.endmap";
    flow.send("map.save\t" + argument(saved));
    const auto content = endMapContent(saved);
    REQUIRE(content.mapStrings.size() == 1);
    CHECK(content.mapStrings.front().label == "MAP:Strait");
    CHECK(content.mapStrings.front().text == "Strait of Hormuz");
    flow.open(saved.string());
    CHECK(flow.strings().size() == 1);
    CHECK_FALSE(flow.map().edited);

    // The agent server's answer and the "?" help of map.str.
    agent::StoreMapReader storeMapReader(*flow.reader);
    const auto mapStrings = storeMapReader.mapStrings();
    REQUIRE(mapStrings.size() == 1);
    CHECK(mapStrings.front() == agent::MapString{"MAP:Strait", "Strait of Hormuz", false, ""});
    using namespace sqlite_orm;
    CHECK(flow.reader->count<EditorTermRow>(where(c(&EditorTermRow::term) == std::string("map_str"))) == 1);
}
