// The client's model against the real core: commands sent the way the views send them, the store read back by the
// core queue and taken by the model (headless: the core runs on the test's thread). The game folder is the core
// tests' fixture (a test map and three object templates in .big archives), no game data needed.
#include "core/command_text.h"
#include "model/editor_model.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>
#include <glibmm/init.h>

#include <algorithm>

using namespace end_editor::client;
using namespace end_editor_tests;

namespace {
    class Fixture {
      public:
        Fixture() : gameFolder("linux-client"), homeFolder("linux-client-home") {
            Glib::init();
            writeBig(this->gameFolder.path() / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
            writeBig(this->gameFolder.path() / "INIZH.big",
                     {{"Data\\INI\\Object\\Rocks.ini",
                       "Object TestRock\nEnd\nObject TestTree\nEnd\nObject TestTank\nEnd\n"}});
            this->editorModel.emplace((this->gameFolder.path() / "store.sqlite").string(),
                                      Settings(this->homeFolder.path() / "settings.ini"),
                                      GameFolders(this->homeFolder.path(), this->homeFolder.path() / "data", false),
                                      false);
            this->editorModel->changed.connect([this](const ChangeSet& changeSet) {
                this->changes.add(changeSet);
            });
        }

        // Sends a command as a view does and runs the work it queued.
        void send(std::string_view command) {
            this->editorModel->send(command);
            this->editorModel->drain();
        }

        TemporaryFolder gameFolder;
        TemporaryFolder homeFolder;
        std::optional<EditorModel> editorModel;
        ChangeSet changes;
    };
}

TEST_CASE("the model takes a game, a map and its edits from the store", "[model]") {
    Fixture fixture;
    auto& model = *fixture.editorModel;
    REQUIRE(model.coreError.empty());
    model.openGame(fixture.gameFolder.path().string());
    model.drain();
    CHECK(model.statusRow.state == "ready");
    CHECK(fixture.changes.has(Change::status));
    CHECK(fixture.changes.has(Change::maps));
    CHECK(model.objects.size() == 3);
    const auto testMap = std::find_if(model.maps.begin(), model.maps.end(), [](const auto& row) {
        return row.path == "maps/test map/test map.map";
    });
    REQUIRE(testMap != model.maps.end());
    // The user Maps folder the game reads ($XDG_DATA_HOME/GeneralsX/GeneralsZH/Maps).
    CHECK(model.userMapsFolder() == fixture.homeFolder.path() / "data" / "GeneralsX" / "GeneralsZH" / "Maps");

    fixture.changes = {};
    model.openMap(testMap->path);
    model.drain();
    CHECK(model.mapState == "ready");
    CHECK(fixture.changes.has(Change::map));
    CHECK_FALSE(model.mapScene.isEmpty());
    CHECK_FALSE(model.mapScene.terrain.empty());
    CHECK(model.mapScene.atlas);
    REQUIRE_FALSE(model.mapPlayers.empty());
    const auto objectsBefore = model.mapScene.objects.size();
    const auto startWaypoints =
        std::count_if(model.mapScene.objects.begin(), model.mapScene.objects.end(), [](const auto& row) {
            return row.start > 0;
        });
    CHECK(startWaypoints == 2);

    // A placement: the objects and the undo count follow.
    fixture.changes = {};
    fixture.send(CommandText("map.place")
                     .argument("TestTank")
                     .number(50)
                     .number(60)
                     .number(0)
                     .argument(model.mapPlayers.front().team)
                     .text());
    CHECK(fixture.changes.has(Change::mapObjects));
    CHECK(model.mapScene.objects.size() == objectsBefore + 1);
    CHECK(model.mapEditState.undoCount == 1);
    CHECK(model.mapEditState.edited);
    const auto placed = model.mapScene.objects.back();
    CHECK(placed.templateName == "TestTank");

    // The selection and the editor row.
    fixture.send(CommandText("selection.set").raw(std::to_string(placed.id)).text());
    CHECK(model.selection == std::vector<std::int64_t>{placed.id});
    fixture.send("placement.waypoint");
    CHECK(model.mapEditorRow.tool == "waypoint");

    // Undo takes it back.
    fixture.send("map.undo");
    CHECK(model.mapScene.objects.size() == objectsBefore);
    CHECK(model.mapEditState.redoCount == 1);
}

TEST_CASE("a height edit brings only the chunks built again", "[model]") {
    Fixture fixture;
    auto& model = *fixture.editorModel;
    model.openGame(fixture.gameFolder.path().string());
    model.drain();
    model.openMap("maps/test map/test map.map");
    model.drain();
    REQUIRE(model.mapState == "ready");
    const auto revision = model.mapScene.terrainRevision;
    const float before = model.mapScene.groundHeight(40, 40);
    fixture.changes = {};
    fixture.send("terrain.height\tdisc:40,40,30\tset\t40");
    CHECK(fixture.changes.has(Change::terrain));
    CHECK(model.mapScene.terrainRevision > revision);
    CHECK(model.mapScene.groundHeight(40, 40) == 40);
    CHECK(model.mapScene.groundHeight(40, 40) != before);
    const auto rebuilt =
        std::count_if(model.mapScene.terrain.begin(), model.mapScene.terrain.end(), [&model](const auto& chunk) {
            return chunk.revision == model.mapScene.terrainRevision;
        });
    CHECK(rebuilt >= 1);
    fixture.send("map.undo");
    CHECK(model.mapScene.groundHeight(40, 40) == before);
}

TEST_CASE("a polygon trigger and the layer come through the editor row", "[model]") {
    Fixture fixture;
    auto& model = *fixture.editorModel;
    model.openGame(fixture.gameFolder.path().string());
    model.drain();
    model.openMap("maps/test map/test map.map");
    model.drain();
    REQUIRE(model.mapState == "ready");
    const auto before = model.mapScene.polygonTriggers.size();
    fixture.changes = {};
    fixture.send(CommandText("polygon.create").argument("Strait").argument("10,10;60,10;60,60").text());
    CHECK(fixture.changes.has(Change::polygons));
    REQUIRE(model.mapScene.polygonTriggers.size() == before + 1);
    const auto& polygon = model.mapScene.polygonTriggers.back();
    CHECK(polygon.mapPolygonRow.name == "Strait");
    CHECK(polygon.points.size() == 3);
    fixture.send("polygon.show\t1");
    CHECK(model.mapEditorRow.polygonsShown);
    CHECK_FALSE(model.polygonTriggerTerms.empty());
}

TEST_CASE("the map's scripts and properties come with the map and its edits", "[model]") {
    Fixture fixture;
    auto& model = *fixture.editorModel;
    model.openGame(fixture.gameFolder.path().string());
    model.drain();
    model.openMap("maps/test map/test map.map");
    model.drain();
    REQUIRE(model.mapState == "ready");
    // The test map's players, without scripts: the "empty" hint, nothing to show for a script.
    CHECK_FALSE(model.mapScripts.players.empty());
    CHECK(model.mapScripts.scriptCount() == 0);
    CHECK(model.mapScripts.isEmpty());
    CHECK(model.scriptDetail(12345).lines.empty());

    // The map's strings and its name in the map list, as the Map Properties dialog changes them.
    fixture.changes = {};
    fixture.send(CommandText("map.str.set").argument("MAP:LinuxTest").argument("Linux Test").text());
    CHECK(fixture.changes.has(Change::properties));
    const auto& strings = model.mapProperties.strings;
    const auto entry = std::find_if(strings.begin(), strings.end(), [](const auto& row) {
        return row.label == "MAP:LinuxTest";
    });
    REQUIRE(entry != strings.end());
    CHECK(entry->text == "Linux Test");
    fixture.send(
        CommandText("map.world_info.set").argument("mapName").argument("string").argument("MAP:LinuxTest").text());
    CHECK(model.mapProperties.mapPropertiesRow.mapName == "MAP:LinuxTest");
    CHECK(model.mapProperties.mapPropertiesRow.listNameSource == "map.str");
    CHECK(model.mapProperties.mapPropertiesRow.listName.starts_with("Linux Test"));
    const auto worldInfo =
        std::find_if(model.mapProperties.worldInfo.begin(), model.mapProperties.worldInfo.end(), [](const auto& row) {
            return row.key == "mapName";
        });
    REQUIRE(worldInfo != model.mapProperties.worldInfo.end());
    CHECK(worldInfo->value == "MAP:LinuxTest");
    // Undo takes the name back.
    fixture.send("map.undo");
    CHECK(model.mapProperties.mapPropertiesRow.mapName != "MAP:LinuxTest");
}
