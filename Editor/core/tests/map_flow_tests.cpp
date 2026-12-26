// Whole user flows as the macOS client drives them: input events and inspector edits become
// commands through the C ABI, and every check reads the SQLite store with a second connection,
// the way the client does. No client logic is needed for any of these rules.
#include "agent/readers/store_terrain_reader.h"
#include "compression.h"
#include "end_editor/editor_core_c.h"
#include "map_document.h"
#include "map_file.h"
#include "map_preview.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"
#include "test_fake_game.h"
#include "test_map_writer.h"

#include "end_map/ea_map_converter.h"
#include "end_map/end_map_reader.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <thread>

using namespace end_editor;
using namespace end_editor_tests;
using Catch::Approx;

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

    // A game folder with the test map (with `startWaypoints` start positions), three object
    // templates, a Roads.ini, a PlayerTemplate.ini and Multiplayer.ini, and the core opened on it
    // through the C ABI.
    class Flow {
      public:
        explicit Flow(const std::string& name, int startWaypoints = 1) :
            gameTemporaryFolder(name), savedTemporaryFolder(name + "-saved") {
            this->folder = this->gameTemporaryFolder.path();
            this->saved = this->savedTemporaryFolder.path();  // never inside the game folder
            writeBig(this->folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(startWaypoints))}});
            writeBig(
                this->folder / "INIZH.big",
                {{"Data\\INI\\Object\\Rocks.ini", "Object TestRock\nEnd\nObject TestTree\nEnd\nObject TestTank\nEnd\n"},
                 {"Data\\INI\\Roads.ini",
                  "Road TwoLane\n  Texture = TRTwoLane.tga\n  RoadWidth = 35\nEnd\n"
                  "Bridge WoodBridge\n  BridgeScale = 1.0\nEnd\n"},
                 {"Data\\INI\\PlayerTemplate.ini",
                  "PlayerTemplate FactionCivilian\n  Side = Civilian\n  PlayableSide = No\nEnd\n"
                  "PlayerTemplate FactionAmerica\n  Side = America\n  PlayableSide = Yes\nEnd\n"
                  "; a comment\nPlayerTemplate FactionChina\n  Side = China\n  PlayableSide = Yes\nEnd\n"},
                 {"Data\\INI\\Default\\Multiplayer.ini", "MultiplayerSettings\nEnd\n"},
                 {"Data\\INI\\Multiplayer.ini",
                  "MultiplayerSettings\n  ShowRandomColor = Yes\nEnd\n"
                  "MultiplayerColor ColorGold\n  RGBColor = R:221 G:226 B:13\nEnd\n"
                  "MultiplayerColor ColorRed\n  RGBColor = R:255 G:0 B:0\nEnd\n"
                  "MultiplayerColor ColorBlue\n  RGBColor = R:67 G:104 B:254\nEnd\n"}});
            this->dbPath = (this->folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("game.open\t" + argument(this->folder));
            this->send("map.open\tmaps/test map/test map.map");
            REQUIRE(this->reader->get<MapRow>(1).state == "ready");
        }
        ~Flow() {
            end_editor_shutdown();
        }

        // Sends a command the client would send and runs the work it queued.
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
        std::vector<std::int64_t> selection() {
            std::vector<std::int64_t> ids;
            for (const auto& row: this->reader->iterate<MapSelectionRow>(sqlite_orm::order_by(&MapSelectionRow::id))) {
                ids.push_back(row.objectId);
            }
            return ids;
        }
        std::vector<MapObjectRow> objects() {
            return this->reader->get_all<MapObjectRow>(sqlite_orm::order_by(&MapObjectRow::id));
        }
        std::optional<MapObjectRow> object(std::int64_t id) {
            if (auto row = this->reader->get_pointer<MapObjectRow>(id)) {
                return *row;
            }
            return std::nullopt;
        }
        std::string property(std::int64_t id, const std::string& key) {
            using namespace sqlite_orm;
            const auto rows =
                this->reader->select(columns(&MapPropertyRow::type, &MapPropertyRow::value),
                                     where(c(&MapPropertyRow::objectId) == id && c(&MapPropertyRow::key) == key),
                                     limit(1));
            if (rows.empty()) {
                return "<none>";
            }
            const auto& [type, value] = rows.front();
            return type + ":" + value;
        }
        std::vector<MapLinkRow> links() {
            return this->reader->get_all<MapLinkRow>(sqlite_orm::order_by(&MapLinkRow::id));
        }
        // Saved as an END map; the EA .map inside it (its map_chunks), parsed.
        MapFile save(const std::string& name) {
            const auto path = this->saved / (name + ".endmap");
            this->send("map.save\t" + argument(path));
            REQUIRE(this->reader->get<MapRow>(1).savedPath == path.string());
            return parsed(endMapChunks(path));
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<decltype(makeStorage(""))> reader;
    };

    using Ids = std::vector<std::int64_t>;
}

TEST_CASE("Flow: a right click with no object chosen asks for one and places it where clicked") {
    Flow flow("flow-pending");
    REQUIRE(flow.editor().templateName.empty());
    const auto before = flow.objects().size();

    flow.send("map.click_right\t12\t8\t");
    auto editor = flow.editor();
    CHECK(editor.picker);  // the client opens the picker because the store says so
    CHECK(editor.pending);
    CHECK(editor.pendingX == 12);
    CHECK(editor.pendingY == 8);
    CHECK(editor.noteKind == "info");
    CHECK_FALSE(editor.note.empty());
    CHECK(flow.objects().size() == before);  // nothing placed yet

    // Another tick, another read: the note is still there (the client does not own it).
    flow.run();
    CHECK(flow.editor().note == editor.note);

    flow.send("placement.template\tTestRock");
    editor = flow.editor();
    CHECK_FALSE(editor.picker);
    CHECK_FALSE(editor.pending);
    CHECK(editor.templateName == "TestRock");
    CHECK(editor.note.empty());  // placing ended the hint
    const auto objects = flow.objects();
    REQUIRE(objects.size() == before + 1);
    const auto& placed = objects.back();
    CHECK(placed.templateName == "TestRock");
    CHECK(placed.x == 12);
    CHECK(placed.y == 8);
    CHECK(placed.owner == "teamPlyrRed");  // the map's first player
    CHECK(flow.selection() == Ids{placed.id});
    CHECK(flow.reader->get<MapRow>(1).undoCount == 1);

    // Dismissing the picker drops the waiting right click.
    flow.send("placement.pick");
    CHECK(flow.editor().picker);
    flow.send("placement.cancel");
    CHECK_FALSE(flow.editor().picker);
    // Now an object is chosen: a right click places at once, with the angle and owner set.
    flow.send("placement.angle\t90");
    flow.send("map.click_right\t20\t4\t3");
    const auto second = flow.objects().back();
    CHECK(second.id == placed.id + 1);
    CHECK(second.x == 20);
    CHECK(second.angle == Approx(3.14159265 / 2));
    CHECK_FALSE(flow.editor().picker);
    // Off the map: told so, nothing placed.
    flow.send("map.click_right\t\t\t");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.objects().size() == before + 2);
}

TEST_CASE("Flow: notes last until the next note or map change") {
    Flow flow("flow-notes");
    CHECK(flow.refused("placement.owner\t") == "error:missing_argument");
    CHECK(flow.editor().noteKind == "error");
    flow.send("placement.owner\tteamNobody");
    auto editor = flow.editor();
    CHECK(editor.noteKind == "error");
    CHECK(editor.team == "teamPlyrRed");
    const auto serial = editor.noteSerial;
    // Selecting, panning and ticking keep it.
    flow.send("map.press\t15\t5\t\t1");
    flow.send("map.release\t");
    flow.send("map.press\t0\t0\t\t");
    flow.send("map.drag\t3\t3");
    CHECK(flow.editor().gesture == "pan");
    flow.send("map.release\t");
    flow.run();
    CHECK(flow.editor().noteSerial == serial);
    CHECK(flow.editor().noteKind == "error");
    // The next edit ends it.
    flow.send("edit.rotate\t15");
    CHECK(flow.editor().note.empty());
    CHECK(flow.refused("map.click_right\tx\t1\t") == "error:bad_argument");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.refused("placement.template\tNoSuchThing") == "error:unknown_template");
    CHECK(flow.editor().templateName.empty());
    flow.send("note.clear");
    CHECK(flow.editor().note.empty());
}

TEST_CASE("Flow: clicks, shift clicks and a rubber band select; a drag on the selection moves it") {
    Flow flow("flow-select");
    flow.send("placement.template\tTestRock");
    flow.send("map.click_right\t20\t10\t");  // id 3, selected
    REQUIRE(flow.selection() == Ids{3});

    // A click on the tree selects only it; a click on nothing clears.
    flow.send("map.press\t15\t5\t\t1");
    CHECK(flow.editor().gesture == "press_pan");
    flow.send("map.release\t");
    CHECK(flow.selection() == Ids{1});
    flow.send("map.press\t1\t1\t\t");
    flow.send("map.release\t");
    CHECK(flow.selection().empty());

    // Shift clicks add and remove.
    flow.send("map.press\t15\t5\tshift\t1");
    flow.send("map.release\t");
    flow.send("map.press\t20\t10\tshift\t3");
    flow.send("map.release\t");
    CHECK(flow.selection() == Ids{1, 3});
    flow.send("map.press\t15\t5\tshift\t1");
    flow.send("map.release\t");
    CHECK(flow.selection() == Ids{3});

    // A shift drag is a rubber band: what the client found inside it is added.
    flow.send("map.press\t0\t0\tshift\t");
    flow.send("map.drag\t30\t30");
    CHECK(flow.editor().gesture == "band");
    flow.send("map.release\t1,2");
    CHECK(flow.selection() == Ids{3, 1, 2});
    flow.send("selection.set\t1,3");
    CHECK(flow.selection() == Ids{1, 3});

    // ⌥ or ⌘ drags turn the camera: nothing else changes.
    flow.send("map.press\t15\t5\talt\t1");
    flow.send("map.drag\t16\t5");
    CHECK(flow.editor().gesture == "orbit");
    flow.send("map.release\t");
    CHECK(flow.selection() == Ids{1, 3});

    // A press on a selected object (also behind another one) and a drag move the whole selection.
    const auto tree = *flow.object(1), rock = *flow.object(3);
    flow.send("map.press\t20\t10\t\t2,3");
    CHECK(flow.editor().gesture == "press_move");
    flow.send("map.drag\t22\t11");
    flow.send("map.drag\t25\t12");
    auto editor = flow.editor();
    CHECK(editor.gesture == "move");
    CHECK(editor.dragX == 5);  // the client draws the selection this far
    CHECK(editor.dragY == 2);
    CHECK(flow.object(1)->x == tree.x);  // not moved before the release
    flow.send("map.release\t");
    CHECK(flow.editor().gesture.empty());
    CHECK(flow.object(1)->x == tree.x + 5);
    CHECK(flow.object(1)->y == tree.y + 2);
    CHECK(flow.object(3)->x == rock.x + 5);
    CHECK(flow.object(1)->height == 2);  // keeps its height above the ground
    CHECK(flow.object(1)->z == Approx(groundHeight(parsed(testMap()), tree.x + 5, tree.y + 2) + 2));
    CHECK(flow.selection() == Ids{1, 3});
    // One step: a single undo puts both back.
    flow.send("map.undo");
    CHECK(flow.object(1)->x == tree.x);
    CHECK(flow.object(3)->x == rock.x);
    CHECK(flow.selection() == Ids{1, 3});
    flow.send("map.redo");
    CHECK(flow.object(3)->x == rock.x + 5);

    // Esc during a drag cancels it.
    flow.send("map.press\t20\t10\t\t3");
    flow.send("map.drag\t40\t10");
    flow.send("edit.cancel");
    flow.send("map.release\t");
    CHECK(flow.object(3)->x == rock.x + 5);
}

TEST_CASE("Flow: Delete, turn, copy, paste and duplicate act on the whole selection") {
    Flow flow("flow-clipboard");
    flow.send("placement.template\tTestTank");
    flow.send("map.click_right\t10\t10\t");  // 3
    flow.send("map.click_right\t20\t10\t");  // 4
    flow.send("selection.set\t3,4");

    // [ ] turn the selection about its middle.
    flow.send("edit.rotate\t90");
    CHECK(flow.object(3)->x == Approx(15).margin(1e-4));
    CHECK(flow.object(3)->y == Approx(5).margin(1e-4));
    CHECK(flow.object(4)->y == Approx(15).margin(1e-4));
    CHECK(flow.object(3)->angle == Approx(3.14159265 / 2));
    flow.send("map.undo");
    CHECK(flow.object(3)->x == Approx(10));
    CHECK(flow.object(3)->angle == Approx(0));

    // Copy, paste at the cursor: same layout around it, new uniqueIDs, selected.
    flow.send("edit.copy");
    CHECK(flow.editor().clipboardCount == 2);
    flow.send("edit.paste\t25\t5");
    auto objects = flow.objects();
    REQUIRE(objects.size() == 6);
    CHECK(objects[4].x == Approx(20));
    CHECK(objects[4].y == Approx(5));
    CHECK(objects[5].x == Approx(30));
    CHECK(objects[4].templateName == "TestTank");
    CHECK(flow.selection() == Ids{5, 6});
    CHECK(flow.property(5, "uniqueID") != flow.property(3, "uniqueID"));
    CHECK(flow.property(5, "originalOwner") == flow.property(3, "originalOwner"));
    CHECK(flow.reader->get<MapRow>(1).undoCount == 3);  // two placements and the paste, one step
    // Paste with the cursor off the map: the map's middle.
    flow.send("edit.paste\t\t");
    objects = flow.objects();
    REQUIRE(objects.size() == 8);
    CHECK(objects[6].x == Approx(10));  // middle (15, 10) - 5
    CHECK(objects[6].y == Approx(10));
    // Duplicate: next to the original, the clipboard stays.
    flow.send("selection.set\t3");
    flow.send("edit.duplicate");
    objects = flow.objects();
    REQUIRE(objects.size() == 9);
    CHECK(objects[8].x == Approx(30));
    CHECK(objects[8].y == Approx(-10));
    CHECK(flow.editor().clipboardCount == 2);
    // Waypoints are not copied.
    flow.send("selection.set\t2");
    CHECK(flow.refused("edit.copy").empty());
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.editor().clipboardCount == 2);

    // Delete removes the selection as one step; with nothing selected it says so.
    flow.send("selection.set\t5,6,7");
    flow.send("edit.delete");
    CHECK(flow.objects().size() == 6);
    CHECK(flow.selection().empty());
    flow.send("edit.delete");
    CHECK_FALSE(flow.editor().note.empty());
    flow.send("map.undo");
    CHECK(flow.objects().size() == 9);
    CHECK(flow.selection() == Ids{5, 6, 7});
}

TEST_CASE("Flow: the inspector edits owner, height and properties of the selection") {
    Flow flow("flow-inspector");
    flow.send("selection.set\t1");
    flow.send("selection.height\t25");
    CHECK(flow.object(1)->height == 25);
    flow.send("selection.property\tobjectInitialHealth\tint\t40");
    flow.send("selection.property\tobjectName\tstring\tBigOak");
    flow.send("selection.property\tobjectScriptAttachment\tstring\tTreeScript");
    flow.send("selection.property\tobjectIndestructible\tbool\tfalse");
    flow.send("selection.property\tobjectName\tunicode\tÖak");  // the same key, another type
    flow.send("selection.unset\tobjectScale");
    CHECK(flow.property(1, "objectInitialHealth") == "int:40");
    CHECK(flow.property(1, "objectName") == "unicode:Öak");
    CHECK(flow.property(1, "objectIndestructible") == "bool:false");
    CHECK(flow.property(1, "objectScale") == "<none>");
    // Bad values are refused with a note; nothing changes.
    const auto steps = flow.reader->get<MapRow>(1).undoCount;
    // A value that is not of its type is refused when the command is read.
    CHECK(flow.refused("selection.property\tobjectInitialHealth\tint\tlots") == "error:bad_argument");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.editor().note == "objectInitialHealth: \"lots\" is not a number");
    flow.send("selection.height\t100000");
    CHECK(flow.editor().noteKind == "error");
    flow.send("selection.owner\tteamNobody");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.reader->get<MapRow>(1).undoCount == steps);
    CHECK(flow.refused("selection.property\tx\tcolor\t1") == "error:bad_argument");

    // A move keeps the height; the file has all of it.
    flow.send("map.press\t15\t5\t\t1");
    flow.send("map.drag\t17\t5");
    flow.send("map.release\t");
    CHECK(flow.object(1)->x == 17);
    CHECK(flow.object(1)->height == 25);
    auto file = flow.save("inspected");
    REQUIRE(file.objects.size() == 2);
    const auto& tree = file.objects[0];
    CHECK(tree.x == 17);
    CHECK(tree.z == 25);
    CHECK(findDictValue(tree.properties, "objectInitialHealth")->data == DictValue::Data(std::int32_t(40)));
    CHECK(findDictValue(tree.properties, "objectName")->text() == "Öak");
    CHECK(std::holds_alternative<UnicodeText>(findDictValue(tree.properties, "objectName")->data));
    CHECK(findDictValue(tree.properties, "objectScriptAttachment")->text() == "TreeScript");
    CHECK_FALSE(findDictValue(tree.properties, "objectScale"));
    // The waypoint and every chunk but ObjectsList are the original bytes.
    const auto original = parsed(testMap());
    CHECK(
        file.data.substr(file.objectChunks[1].header + 4, file.objectChunks[1].end - file.objectChunks[1].header - 4) ==
        original.data.substr(original.objectChunks[1].header + 4,
                             original.objectChunks[1].end - original.objectChunks[1].header - 4));
    for (std::size_t i = 0; i < file.chunks.size(); ++i) {
        if (file.chunks[i].name != "ObjectsList") {
            CHECK(file.data.substr(file.chunks[i].header + 4, file.chunks[i].end - file.chunks[i].header - 4) ==
                  original.data.substr(original.chunks[i].header + 4,
                                       original.chunks[i].end - original.chunks[i].header - 4));
        }
    }

    // Undoing every step gives the original objects back, byte for byte.
    while (flow.reader->get<MapRow>(1).undoCount > 0) {
        flow.send("map.undo");
    }
    file = flow.save("undone");
    CHECK(
        file.data.substr(file.objectChunks[0].header + 4, file.objectChunks[0].end - file.objectChunks[0].header - 4) ==
        original.data.substr(original.objectChunks[0].header + 4,
                             original.objectChunks[0].end - original.objectChunks[0].header - 4));

    // Owner: a team of the map; the object takes its player's color.
    flow.send("placement.template\tTestRock");
    flow.send("map.click_right\t5\t5\t");
    flow.send("selection.owner\tteamPlyrRed");
    CHECK(flow.object(3)->owner == "teamPlyrRed");
    CHECK(flow.object(3)->color == 0xFF0000);
}

TEST_CASE("Flow: a multiplayer map's start positions own objects; Start 1's are saved as teamStart1") {
    Flow flow("flow-starts", 2);
    // The map's own player, then one owner per start position (what the owner menus list).
    const auto players = flow.reader->get_all<MapPlayerRow>(sqlite_orm::order_by(&MapPlayerRow::id));
    REQUIRE(players.size() == 3);
    CHECK(players[0].team == "teamPlyrRed");
    CHECK(players[0].start == 0);
    CHECK(players[1].name == "Start1");
    CHECK(players[1].displayName == "Start 1");
    CHECK(players[1].team == "teamStart1");
    CHECK(players[1].start == 1);
    CHECK(players[2].team == "teamStart2");
    CHECK(players[2].start == 2);
    // Each start position has its color: its owner, its waypoint, the objects it owns.
    CHECK(players[0].color == 0xFF0000);
    CHECK(players[1].color == int(startPositionColor(1)));
    CHECK(players[2].color == int(startPositionColor(2)));
    CHECK(flow.object(1)->start == 0);
    CHECK(flow.object(2)->start == 1);
    CHECK(flow.object(2)->color == int(startPositionColor(1)));
    CHECK(flow.object(3)->start == 2);
    CHECK(flow.object(3)->color == int(startPositionColor(2)));

    flow.send("selection.set\t1");
    flow.send("selection.owner\tteamStart1");
    CHECK(flow.editor().noteKind != "error");
    CHECK(flow.object(1)->owner == "teamStart1");
    CHECK(flow.object(1)->color == int(startPositionColor(1)));
    CHECK(flow.property(1, "originalOwner") == "string:teamStart1");
    const auto steps = flow.reader->get<MapRow>(1).undoCount;
    flow.send("selection.owner\tteamStart3");  // no third start position
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.reader->get<MapRow>(1).undoCount == steps);
    CHECK(flow.object(1)->owner == "teamStart1");
    // The placement tool places for a start position too.
    flow.send("placement.owner\tteamStart2");
    CHECK(flow.editor().team == "teamStart2");
    flow.send("placement.template\tTestTank");
    flow.send("map.click_right\t8\t8\t");
    const auto placed = flow.objects().back();
    CHECK(placed.templateName == "TestTank");
    CHECK(placed.owner == "teamStart2");
    CHECK(placed.color == int(startPositionColor(2)));

    // Saved: originalOwner is the start position's team; nothing else of the tree, the other objects or the
    // other chunks changes (the SidesList gets no players).
    flow.send("map.undo");
    const auto file = flow.save("starts");
    const auto original = parsed(testMap(2));
    REQUIRE(file.objects.size() == original.objects.size());
    CHECK(findDictValue(file.objects[0].properties, "originalOwner")->text() == "teamStart1");
    REQUIRE(file.objects[0].properties.size() == original.objects[0].properties.size());
    for (std::size_t i = 0; i < original.objects[0].properties.size(); ++i) {
        const auto& before = original.objects[0].properties[i];
        const auto& after = file.objects[0].properties[i];
        CHECK(after.key == before.key);
        if (before.key != "originalOwner") {
            CHECK(after.data == before.data);
        }
    }
    CHECK(file.objects[0].x == original.objects[0].x);
    CHECK(file.objects[0].angle == original.objects[0].angle);
    for (std::size_t i = 1; i < file.objectChunks.size(); ++i) {
        CHECK(file.data.substr(file.objectChunks[i].header + 4,
                               file.objectChunks[i].end - file.objectChunks[i].header - 4) ==
              original.data.substr(original.objectChunks[i].header + 4,
                                   original.objectChunks[i].end - original.objectChunks[i].header - 4));
    }
    REQUIRE(file.chunks.size() == original.chunks.size());
    for (std::size_t i = 0; i < file.chunks.size(); ++i) {
        if (file.chunks[i].name != "ObjectsList") {
            CHECK(file.data.substr(file.chunks[i].header + 4, file.chunks[i].end - file.chunks[i].header - 4) ==
                  original.data.substr(original.chunks[i].header + 4,
                                       original.chunks[i].end - original.chunks[i].header - 4));
        }
    }

    // Read back: the object belongs to start position 1 again.
    flow.send("map.open\t" + argument(flow.saved / "starts.endmap"));
    REQUIRE(flow.reader->get<MapRow>(1).state == "ready");
    CHECK(flow.object(1)->owner == "teamStart1");
    CHECK(flow.reader->count<MapPlayerRow>(sqlite_orm::where(sqlite_orm::c(&MapPlayerRow::start) > 0)) == 2);
}

TEST_CASE("Flow: objects for a side (objectForSide) and the view's side filter (view.side)") {
    Flow flow("flow-sides", 2);
    // Three variants of one object of start position 2: for America, for China, for every side.
    flow.send("placement.owner\tteamStart2");
    flow.send("placement.template\tTestTank");
    flow.send("map.click_right\t8\t8\t");
    const auto american = flow.objects().back().id;
    flow.send("selection.property\tobjectForSide\tstring\tAmerica");
    flow.send("map.click_right\t8\t8\t");
    const auto chinese = flow.objects().back().id;
    flow.send("selection.property\tobjectForSide\tstring\tChina");
    flow.send("map.click_right\t8\t8\t");
    const auto anySide = flow.objects().back().id;
    CHECK(flow.object(american)->side == "America");
    CHECK(flow.object(chinese)->side == "China");
    CHECK(flow.object(anySide)->side.empty());
    CHECK(flow.property(chinese, "objectForSide") == "string:China");
    for (const auto& row: flow.objects()) {
        CHECK_FALSE(row.hidden);
    }
    // The game reads it as an ASCII string: another type is refused, no undo step.
    flow.send("selection.set\t" + std::to_string(chinese));
    const auto steps = flow.reader->get<MapRow>(1).undoCount;
    flow.send("selection.property\tobjectForSide\tint\t2");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.reader->get<MapRow>(1).undoCount == steps);
    flow.send("selection.property\tobjectForSide\tunicode\tChina");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.property(chinese, "objectForSide") == "string:China");

    // Only America's: China's object is hidden and leaves the selection; the map's revision tells the client.
    const auto revision = flow.reader->get<MapRow>(1).objectRevision;
    flow.send("view.side\tAmerica");
    CHECK(flow.editor().sideShown == "America");
    CHECK(flow.reader->get<MapRow>(1).objectRevision > revision);
    CHECK(flow.object(chinese)->hidden);
    CHECK_FALSE(flow.object(american)->hidden);
    CHECK_FALSE(flow.object(anySide)->hidden);
    CHECK_FALSE(flow.object(1)->hidden);
    CHECK(flow.selection().empty());
    CHECK(flow.reader->get<MapRow>(1).undoCount == steps);  // a view setting, no edit
    // Nobody selects a hidden object: select all, selection.set, a click, a rubber band.
    flow.send("edit.select_all");
    const auto selected = flow.selection();
    CHECK(std::find(selected.begin(), selected.end(), chinese) == selected.end());
    CHECK(std::find(selected.begin(), selected.end(), american) != selected.end());
    CHECK(selected.size() == flow.objects().size() - 1);
    flow.send("selection.set\t" + std::to_string(chinese));
    CHECK(flow.selection().empty());
    flow.send("map.press\t8\t8\t\t" + std::to_string(chinese) + "," + std::to_string(anySide));
    flow.send("map.release\t");
    CHECK(flow.selection() == Ids{anySide});  // the nearest one shown
    flow.send("map.press\t0\t0\tshift\t");
    flow.send("map.drag\t30\t30");
    flow.send("map.release\t" + std::to_string(chinese) + "," + std::to_string(american));
    CHECK(flow.selection() == Ids{anySide, american});
    // An object given another side is hidden at once.
    flow.send("selection.set\t" + std::to_string(american));
    flow.send("selection.property\tobjectForSide\tstring\tGLA");
    CHECK(flow.object(american)->hidden);
    CHECK(flow.selection().empty());
    flow.send("map.undo");
    CHECK_FALSE(flow.object(american)->hidden);

    // Every side again: nothing hidden. The filter is the view's: kept with no map, not saved.
    flow.send("view.side\t");
    CHECK(flow.editor().sideShown.empty());
    for (const auto& row: flow.objects()) {
        CHECK_FALSE(row.hidden);
    }
    const auto file = flow.save("sides");
    REQUIRE(file.objects.size() == flow.objects().size());
    CHECK(findDictValue(file.objects.back().properties, "objectForSide") == nullptr);
    CHECK(findDictValue(file.objects.at(file.objects.size() - 2).properties, "objectForSide")->data ==
          DictValue::Data(AsciiText{"China"}));
    flow.send("view.side\tChina");
    flow.send("map.open\t" + argument(flow.saved / "sides.endmap"));
    REQUIRE(flow.reader->get<MapRow>(1).state == "ready");
    CHECK(flow.editor().sideShown == "China");
    std::size_t hidden = 0;
    for (const auto& row: flow.objects()) {
        hidden += row.hidden ? 1 : 0;
        CHECK(row.hidden == (row.side == "America"));
    }
    CHECK(hidden == 1);
}

TEST_CASE("Flow: waypoints are placed as linked paths") {
    Flow flow("flow-waypoints");
    flow.send("placement.waypoint");
    CHECK(flow.editor().tool == "waypoint");
    flow.send("selection.set\t");
    flow.send("map.click_right\t5\t5\t");  // 3: a new path
    flow.send("map.click_right\t10\t5\t");  // 4, linked from 3
    flow.send("map.click_right\t15\t5\t");  // 5, linked from 4
    auto objects = flow.objects();
    REQUIRE(objects.size() == 5);
    CHECK(objects[2].kind == "waypoint");
    CHECK(objects[2].templateName == "*Waypoints/Waypoint");
    CHECK(flow.property(3, "waypointID") == "int:2");  // the test map has waypoint 1
    CHECK(flow.property(3, "waypointName") == "string:Waypoint 2");
    CHECK(flow.property(5, "waypointName") == "string:Waypoint 4");
    auto links = flow.links();
    REQUIRE(links.size() == 2);
    CHECK(links[0].kind == "waypoint");
    CHECK(links[0].fromId == 3);
    CHECK(links[0].toId == 4);
    CHECK(links[1].fromId == 4);
    CHECK(links[1].toId == 5);
    // Each placement with its link is one step.
    CHECK(flow.reader->get<MapRow>(1).undoCount == 3);
    // A right click on another waypoint links the selected one to it, a second time unlinks.
    flow.send("map.click_right\t5\t15\t2");
    CHECK(flow.links().size() == 3);
    CHECK(flow.links().back().fromId == 5);
    CHECK(flow.links().back().toId == 2);
    CHECK(flow.selection() == Ids{2});
    flow.send("selection.set\t5");
    flow.send("map.click_right\t5\t15\t2");
    CHECK(flow.links().size() == 2);
    // Deleting a waypoint takes its links; undo brings them back.
    flow.send("selection.set\t4");
    flow.send("edit.delete");
    CHECK(flow.links().empty());
    flow.send("map.undo");
    CHECK(flow.links().size() == 2);

    const auto file = flow.save("waypoints");
    CHECK(file.waypointLinks == std::vector<std::array<std::int32_t, 2>>{{2, 3}, {3, 4}});
    CHECK(file.chunkNames.back() == "WaypointsList");  // the test map had none
    std::size_t waypoints = 0;
    for (const auto& object: file.objects) {
        waypoints += findDictValue(object.properties, "waypointID") ? 1 : 0;
    }
    CHECK(waypoints == 4);
}

TEST_CASE("Flow: roads and bridges are segments of two points of a Roads.ini type") {
    Flow flow("flow-roads");
    CHECK(flow.refused("placement.road\tNoRoad") == "error:unknown_road");
    CHECK(flow.refused("placement.road\tWoodBridge") == "error:unknown_road");  // a bridge, not a road
    CHECK(flow.reader->count<RoadTypeRow>() == 2);
    flow.send("placement.road\tTwoLane");
    flow.send("map.click_right\t2\t2\t");
    auto editor = flow.editor();
    CHECK(editor.roadStart);
    CHECK(editor.roadX == 2);
    CHECK(flow.objects().size() == 2);
    flow.send("map.click_right\t28\t2\t");
    CHECK_FALSE(flow.editor().roadStart);
    auto objects = flow.objects();
    REQUIRE(objects.size() == 4);
    CHECK(objects[2].templateName == "TwoLane");
    CHECK(objects[2].kind == "road");
    CHECK(objects[2].flags == mapObjectRoadPoint1);
    CHECK(objects[3].flags == mapObjectRoadPoint2);
    CHECK(objects[3].x == 28);
    CHECK(flow.property(3, "originalOwner") == "string:team");
    CHECK(flow.selection() == Ids{3, 4});
    REQUIRE(flow.links().size() == 1);
    CHECK(flow.links()[0].kind == "road");
    CHECK(flow.reader->get<MapRow>(1).undoCount == 1);

    flow.send("placement.bridge\tWoodBridge");
    flow.send("map.click_right\t5\t18\t");
    flow.send("edit.delete");  // Delete cancels the started segment
    CHECK_FALSE(flow.editor().roadStart);
    flow.send("map.click_right\t5\t18\t");
    flow.send("map.click_right\t5\t18\t");
    CHECK(flow.editor().noteKind == "error");  // no zero-length segment
    flow.send("map.click_right\t25\t18\t");
    objects = flow.objects();
    REQUIRE(objects.size() == 6);
    CHECK(objects[4].flags == mapObjectBridgePoint1);
    CHECK(objects[5].flags == mapObjectBridgePoint2);
    CHECK(flow.links().back().kind == "bridge");

    // Moving one end shapes the road; deleting one end deletes the segment.
    flow.send("selection.set\t4");
    flow.send("map.press\t28\t2\t\t4");
    flow.send("map.drag\t28\t6");
    flow.send("map.release\t");
    CHECK(flow.object(4)->y == 6);
    CHECK(flow.object(3)->y == 2);
    flow.send("selection.set\t5");
    flow.send("edit.delete");
    CHECK_FALSE(flow.object(5));
    CHECK_FALSE(flow.object(6));
    flow.send("map.undo");
    // Copying one end copies the segment.
    flow.send("selection.set\t3");
    flow.send("edit.copy");
    CHECK(flow.editor().clipboardCount == 2);

    const auto file = flow.save("roads");
    REQUIRE(file.objects.size() == 6);
    CHECK(file.objects[2].templateName == "TwoLane");
    CHECK(file.objects[2].flags == mapObjectRoadPoint1);
    CHECK(file.objects[3].flags == mapObjectRoadPoint2);
    CHECK(file.objects[5].flags == mapObjectBridgePoint2);
}

TEST_CASE("Flow: Save Map As writes the map's preview into the END map") {
    Flow flow("flow-preview");
    flow.save("previewed");
    const auto content = endMapContent(flow.saved / "previewed.endmap");
    REQUIRE(content.mapFiles.size() == 1);
    CHECK(content.mapFiles.at(0).name == "preview.tga");
    const std::string tga(content.mapFiles.at(0).bytes.begin(), content.mapFiles.at(0).bytes.end());
    // The shipped previews' layout, 512 x 512 (the map dialog shows it big).
    REQUIRE(tga.size() == 18 + 512 * 512 * 4 + 26);
    CHECK(tga[2] == 2);
    CHECK(std::uint8_t(tga[12]) + 256 * std::uint8_t(tga[13]) == 512);
    CHECK(std::uint8_t(tga[14]) + 256 * std::uint8_t(tga[15]) == 512);
    CHECK(tga[16] == 32);
    CHECK(tga.substr(tga.size() - 18, 17) == "TRUEVISION-XFILE.");
    CHECK(
        flow.editor().note.rfind("Saved " + (flow.saved / "previewed.endmap").string() + ". Warning: 1 start position ",
                                 0) == 0);
    CHECK(flow.editor().noteKind == "warning");
    CHECK_FALSE(std::filesystem::exists(flow.saved / "previewed.tga"));
}

TEST_CASE("Map preview: tile colors lit by height, water areas blue") {
    // 9 x 9 flat cells at height 0 with one tile class, a water area over the west half.
    ChunkWriter w;
    w.open("HeightMapData", 4);
    w.body.u32(9).u32(9).u32(0).u32(1).u32(8).u32(8).u32(81);
    for (int i = 0; i < 81; ++i) {
        w.body.u8(std::uint8_t(i % 9 < 5 ? 0 : 40));  // the east is higher
    }
    w.close();
    w.open("PolygonTriggers", 4);
    w.body.u32(1);
    w.ascii("Lake");
    w.ascii("");
    w.body.u32(1).u8(1).u8(0).u32(0).u32(4);
    for (const auto& point: std::vector<std::array<int, 2>>{{0, 0}, {35, 0}, {35, 80}, {0, 80}}) {
        w.body.u32(std::uint32_t(point[0])).u32(std::uint32_t(point[1])).u32(10);
    }
    w.close();
    auto map = parsed(w.file());
    map.terrain.tileIndexes.assign(81, 0);  // every cell shows tile 0
    const std::vector<std::array<float, 3>> colors(1, {0.5f, 0.4f, 0.3f});
    const auto rgba = renderMapPreview(map, colors);
    REQUIRE(rgba.size() == 512 * 512 * 4);
    const auto pixel = [&](int x, int y) {
        return &rgba[(std::size_t(y) * 512 + std::size_t(x)) * 4];
    };
    CHECK(pixel(40, 256)[2] > pixel(40, 256)[0]);  // west: water, blue
    CHECK(pixel(480, 256)[0] > pixel(480, 256)[2]);  // east: the tile's warm color
    CHECK(pixel(480, 256)[3] == 255);
    // The water's edge (35 world units, 3.5 samples: pixel 199) is sharp, not blurred over several pixels.
    CHECK(pixel(197, 256)[2] > pixel(197, 256)[0]);
    CHECK(pixel(201, 256)[0] >= pixel(201, 256)[2]);
    const auto tga = encodeTga(512, 512, rgba);
    CHECK(std::uint8_t(tga[18]) == pixel(0, 0)[2]);  // BGRA, bottom row first
    CHECK(std::uint8_t(tga[20]) == pixel(0, 0)[0]);
}

TEST_CASE("Map preview: a picture for people keeps the map's shape") {
    // 16/12/2026: the website showed a wide map's preview squashed into a square. 25 x 13 samples with a border of
    // 2: a playable area of 21 x 9, wider than tall.
    ChunkWriter w;
    w.open("HeightMapData", 4);
    w.body.u32(25).u32(13).u32(2).u32(1).u32(20).u32(8).u32(25 * 13);
    for (int i = 0; i < 25 * 13; ++i) {
        w.body.u8(std::uint8_t(i % 25 < 12 ? 0 : 40));  // the east is higher
    }
    w.close();
    auto map = parsed(w.file());
    map.terrain.tileIndexes.assign(std::size_t(25 * 13), 0);
    const auto shape = mapPreviewShape(map.terrain, 1024);
    CHECK(shape[0] == 1024);
    CHECK(shape[1] == 439);  // 1024 * 9 / 21
    const auto tall = mapPreviewShape(MapTerrain{.width = 13, .height = 25, .border = 2}, 1024);
    CHECK(tall[0] == 439);
    CHECK(tall[1] == 1024);
    const std::vector<std::array<float, 3>> colors(1, {0.5f, 0.4f, 0.3f});
    const auto rgba = renderMapPreview(map, colors, shape[0], shape[1]);
    REQUIRE(rgba.size() == std::size_t(1024) * 439 * 4);
    const auto red = [&](int x, int y) {
        return rgba.at((std::size_t(y) * 1024 + std::size_t(x)) * 4);
    };
    // The higher east is lighter than the west, on every row.
    CHECK(red(1000, 0) > red(20, 0));
    CHECK(red(1000, 438) > red(20, 438));
}

TEST_CASE("Map preview: slopes facing the north-west light are brighter") {
    // A ramp of 9 x 9 samples up to the east, and the same ramp up to the west: the same heights and colors, only
    // the side the slope faces differs.
    const auto ramp = [](bool upToTheEast) {
        ChunkWriter w;
        w.open("HeightMapData", 4);
        w.body.u32(9).u32(9).u32(0).u32(1).u32(8).u32(8).u32(81);
        for (int i = 0; i < 81; ++i) {
            const int column = i % 9;
            w.body.u8(std::uint8_t(10 * (upToTheEast ? column : 8 - column)));
        }
        w.close();
        auto map = parsed(w.file());
        map.terrain.tileIndexes.assign(81, 0);
        return map;
    };
    const std::vector<std::array<float, 3>> colors(1, {0.5f, 0.5f, 0.5f});
    const auto facingWest = renderMapPreview(ramp(true), colors);
    const auto facingEast = renderMapPreview(ramp(false), colors);
    const auto red = [](const std::vector<std::uint8_t>& rgba, int x, int y) {
        return rgba.at((std::size_t(y) * 512 + std::size_t(x)) * 4);
    };
    // The middle of the map, at the same height in both.
    CHECK(red(facingWest, 256, 256) > red(facingEast, 256, 256));
}

namespace {
    std::vector<std::string> lines(const std::string& text) {
        std::vector<std::string> result;
        std::size_t start = 0;
        while (start < text.size()) {
            const auto end = text.find('\n', start);
            result.push_back(text.substr(start, end - start));
            start = end == std::string::npos ? text.size() : end + 1;
        }
        return result;
    }

    // Runs the core's updates (which watch the started game) until the play row leaves "running".
    PlayRow waitForGame(Flow& flow, double seconds = 10) {
        const auto start = std::chrono::steady_clock::now();
        while (flow.reader->get<PlayRow>(1).state == "running" &&
               std::chrono::steady_clock::now() - start < std::chrono::duration<double>(seconds)) {
            end_editor_update();
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return flow.reader->get<PlayRow>(1);
    }
}

TEST_CASE("Flow: Play saves the map with its unsaved edits to the test copy and starts the game on it") {
    Flow flow("flow-play");
    const auto userMaps = flow.saved / "Maps";
    flow.send("maps.user\t" + argument(userMaps));
    const auto app = makeFakeGame(flow.saved);
    flow.send("play.app\t" + argument(app));
    flow.send("play.faction\tFactionChina");
    flow.send("play.ai\t2");
    flow.send("play.difficulty\thard");
    flow.send("play.start\t2");
    flow.send("play.color\tColorBlue");  // the game's color 2: Multiplayer.ini's third
    flow.send("placement.template\tTestTank");
    flow.send("map.click_right\t20\t30\t");
    const auto placed = flow.objects().size();
    REQUIRE(flow.reader->get<MapRow>(1).edited);

    // A test copy of an older editor (a .map with its side files) is cleared away.
    std::filesystem::create_directories(userMaps / "__EditorTest");
    for (const auto* staleName: {"__EditorTest.map", "__EditorTest.tga", "map.ini", "map.str"}) {
        std::ofstream(userMaps / "__EditorTest" / staleName) << "old";
    }

    flow.send("map.play");
    auto play = flow.reader->get<PlayRow>(1);
    const auto testCopy = userMaps / "__EditorTest" / "__EditorTest.endmap";
    CHECK(play.state == "running");
    CHECK(play.pid > 0);
    CHECK(play.runs == 1);
    CHECK(play.mapPath == testCopy.string());
    const auto program = fakeGameProgram(app).string();
    CHECK(play.command ==
          program + "\t-testMap\t" + testCopy.string() +
              "\t-testMapFaction\tFactionChina\t-testMapAI\t2\t-testMapAIDifficulty\thard\t-testMapStart\t2"
              "\t-testMapColor\t2");
    CHECK(flow.editor().note.rfind("Playing Test Map in " + app.filename().string(), 0) == 0);
    // The test copy is an END map file (what Save as END map writes) with the unsaved edit and the
    // preview inside, alone in its folder; the user's map stays unsaved and edited.
    const end_map::EndMapReader endMapReader;
    auto testContent = endMapReader.read(readFile(testCopy));
    REQUIRE(std::holds_alternative<end_map::MapContent>(testContent));
    const auto& content = std::get<end_map::MapContent>(testContent);
    const auto copy = parsed(std::string(content.mapChunks.bytes.begin(), content.mapChunks.bytes.end()));
    CHECK(copy.objects.size() == placed);
    CHECK(copy.objects.back().templateName == "TestTank");
    REQUIRE(content.mapFiles.size() == 1);
    CHECK(content.mapFiles.at(0).name == "preview.tga");
    CHECK(content.mapFiles.at(0).bytes.size() == 18 + 512 * 512 * 4 + 26);
    std::vector<std::string> testFiles;
    for (const auto& entry: std::filesystem::directory_iterator(userMaps / "__EditorTest")) {
        testFiles.push_back(entry.path().filename().string());
    }
    CHECK(testFiles == std::vector<std::string>{"__EditorTest.endmap"});
    CHECK(flow.reader->get<MapRow>(1).edited);
    CHECK(flow.reader->get<MapRow>(1).savedPath.empty());
    // It is not listed as one of the user's maps.
    flow.send("maps.user\t" + argument(userMaps));
    for (const auto& row: flow.reader->iterate<MapListRow>()) {
        CHECK(row.name != "__EditorTest");
    }

    play = waitForGame(flow);
    CHECK(play.state == "exited");
    CHECK(play.exitCode == 0);
    CHECK(play.pid == 0);
    // What the game got: exactly the command line, and the editor's game folder as its data.
    CHECK(lines(readFile(flow.saved / "args.txt")) == std::vector<std::string>{"-testMap",
                                                                               testCopy.string(),
                                                                               "-testMapFaction",
                                                                               "FactionChina",
                                                                               "-testMapAI",
                                                                               "2",
                                                                               "-testMapAIDifficulty",
                                                                               "hard",
                                                                               "-testMapStart",
                                                                               "2",
                                                                               "-testMapColor",
                                                                               "2"});
    const auto environment = lines(readFile(flow.saved / "env.txt"));
    REQUIRE(environment.size() == 3);
    CHECK(environment[0] == flow.folder.string());
    CHECK(environment[2] == flow.saved.string());  // the user data folder whose Maps has the test copy
}

TEST_CASE("Flow: Play again closes the game the last Play started; play.stop closes it") {
    Flow flow("flow-play-again");
    flow.send("maps.user\t" + argument(flow.saved / "Maps"));
    flow.send("play.app\t" + argument(makeFakeGame(flow.saved, 30)));
    flow.send("map.play");
    const auto first = flow.reader->get<PlayRow>(1);
    REQUIRE(first.state == "running");
    CHECK(first.command.find("-testMapColor") == std::string::npos);  // Random: the game picks
    flow.send("map.play");
    const auto second = flow.reader->get<PlayRow>(1);
    CHECK(second.state == "running");
    CHECK(second.runs == 2);
    CHECK(second.pid != first.pid);
    CHECK_FALSE(processRuns(first.pid));  // the first one is gone
    // Up and running (on Windows a game is asked to quit through its window, so it needs one).
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    flow.send("play.stop");
    const auto stopped = waitForGame(flow);
    CHECK(stopped.state == "exited");
    CHECK(stopped.exitCode == stoppedExitCode);
}

TEST_CASE("Flow: a game that does not quit when asked is ended (Play again, play.stop)") {
    Flow flow("flow-play-stubborn");
    flow.send("maps.user\t" + argument(flow.saved / "Maps"));
    flow.send("play.app\t" + argument(makeFakeGame(flow.saved, 30, 0, true)));
    flow.send("map.play");
    const auto first = flow.reader->get<PlayRow>(1);
    REQUIRE(first.state == "running");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));  // its trap is set
    flow.send("map.play");
    CHECK(flow.reader->get<PlayRow>(1).runs == 2);
    CHECK_FALSE(processRuns(first.pid));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const auto child = std::stoi(readFile(flow.saved / "child.txt"));
    CHECK(processRuns(child));
    flow.send("play.stop");
    const auto stopped = waitForGame(flow, 10);
    CHECK(stopped.state == "exited");
    CHECK(stopped.exitCode == forcedExitCode);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CHECK_FALSE(processRuns(child));  // the game the launcher script ran is gone too
}

TEST_CASE("Flow: Play settings: defaults, refused values, kept across sessions") {
    Flow flow("flow-play-settings");
    auto play = flow.reader->get<PlayRow>(1);
    CHECK(play.app.empty());
    CHECK(play.faction == "FactionAmerica");
    CHECK(play.aiCount == 1);
    CHECK(play.aiDifficulty == "medium");
    CHECK(play.startPosition == 1);
    CHECK(play.color == "Random");
    CHECK(play.state == "idle");
    const auto home = homeFolder();
    REQUIRE_FALSE(home.empty());
    CHECK(play.appResolved == defaultGameApp(home, false));
    // The base game's user Maps folder means the base game's app (GeneralsX's and the original
    // game's user data folders on Windows).
    flow.send("maps.user\t" + argument(flow.saved / "GeneralsX" / "Generals" / "Maps"));
    CHECK(flow.reader->get<PlayRow>(1).appResolved == defaultGameApp(home, true));
    flow.send("maps.user\t" + argument(flow.saved / "Command and Conquer Generals Data" / "Maps"));
    CHECK(flow.reader->get<PlayRow>(1).appResolved == defaultGameApp(home, true));
    flow.send("maps.user\t" + argument(flow.saved / "Command and Conquer Generals Zero Hour Data" / "Maps"));
    CHECK(flow.reader->get<PlayRow>(1).appResolved == defaultGameApp(home, false));

    // The playable factions of PlayerTemplate.ini, what the faction menu offers.
    std::vector<std::string> factions;
    for (const auto& row: flow.reader->iterate<FactionRow>(sqlite_orm::order_by(&FactionRow::id))) {
        factions.push_back(row.name + "/" + row.side);
    }
    CHECK(factions == std::vector<std::string>{"FactionAmerica/America", "FactionChina/China"});
    CHECK(flow.refused("play.faction\tFactionCivilian") == "error:unknown_faction");
    // Multiplayer.ini's colors, numbered like the game: what the color menu offers.
    std::vector<std::string> colors;
    for (const auto& row: flow.reader->iterate<PlayerColorRow>(sqlite_orm::order_by(&PlayerColorRow::id))) {
        colors.push_back(std::to_string(row.index) + "/" + row.name + "/" + std::to_string(row.rgb));
    }
    CHECK(colors == std::vector<std::string>{"0/ColorGold/" + std::to_string(0xDDE20D),
                                             "1/ColorRed/" + std::to_string(0xFF0000),
                                             "2/ColorBlue/" + std::to_string(0x4368FE)});
    CHECK(flow.refused("play.color\tColorPlaid") == "error:unknown_color");
    CHECK(flow.editor().note == "No player color ColorPlaid in Multiplayer.ini");
    CHECK(flow.reader->get<PlayRow>(1).color == "Random");
    flow.send("play.color\tColorRed");
    CHECK(flow.reader->get<PlayRow>(1).color == "ColorRed");
    CHECK(flow.editor().noteKind == "error");
    CHECK(flow.refused("play.ai\t9") == "error:bad_argument");
    CHECK(flow.refused("play.start\tx") == "error:bad_argument");
    CHECK(flow.refused("play.difficulty\tinsane") == "error:bad_argument");
    flow.send("play.faction\tRandom");
    flow.send("play.ai\t0");
    flow.send("play.start\t0");
    flow.send("play.difficulty\teasy");
    flow.send("play.app\t/nowhere/Game.app");

    // Without a game app there: the map is still written, the store says what is missing.
    flow.send("maps.user\t" + argument(flow.saved / "Maps"));
    flow.send("map.play");
    play = flow.reader->get<PlayRow>(1);
    CHECK(play.state == "error");
    CHECK(play.message == "error: no game app at /nowhere/Game.app (choose it in the Play settings)");
    CHECK(flow.editor().note == play.message);

    // The settings stay for the next session; the state does not.
    end_editor_shutdown();
    REQUIRE(end_editor_initialize(flow.dbPath.c_str()));
    play = flow.reader->get<PlayRow>(1);
    CHECK(play.app == "/nowhere/Game.app");
    CHECK(play.faction == "Random");
    CHECK(play.aiCount == 0);
    CHECK(play.startPosition == 0);
    CHECK(play.aiDifficulty == "easy");
    CHECK(play.color == "ColorRed");
    CHECK(play.state == "idle");
    CHECK(flow.refused("map.play") == "error:no_map");
}

TEST_CASE("Flow: Save Map As a name: into the user Maps folder, asking before it replaces another map") {
    Flow flow("flow-save-as");
    const auto userMaps = flow.saved / "Maps";
    CHECK(flow.refused("map.save_as\tMine") == "error:no_user_maps");
    flow.send("maps.user\t" + argument(userMaps));
    CHECK(flow.refused("map.save_as\t") == "error:missing_argument");
    CHECK(flow.refused("map.save_as\ta/b") == "error:bad_argument");
    CHECK(flow.editor().noteKind == "error");

    flow.send("placement.template\tTestRock");
    flow.send("map.click_right\t10\t10\t");
    flow.send("map.save_as\tMine");
    // Always an END map (Save is Save As with the .endmap name): nothing but the one file.
    const auto mine = userMaps / "Mine" / "Mine.endmap";
    auto map = flow.reader->get<MapRow>(1);
    CHECK(map.savedPath == mine.string());
    CHECK_FALSE(map.edited);
    CHECK(map.saveConflict.empty());
    CHECK(endMapContent(mine).mapFiles.at(0).bytes.size() == 18 + 512 * 512 * 4 + 26);
    CHECK_FALSE(std::filesystem::exists(userMaps / "Mine" / "Mine.map"));
    CHECK_FALSE(std::filesystem::exists(userMaps / "Mine" / "Mine.tga"));
    const auto saved = readFile(mine);
    // Its own file again: no question.
    flow.send("map.click_right\t30\t10\t");
    flow.send("map.save_as\tMine");
    CHECK(flow.reader->get<MapRow>(1).saveConflict.empty());
    CHECK(readFile(mine) != saved);

    // Another map's name: not replaced until asked.
    std::filesystem::create_directories(userMaps / "Other");
    const auto other = userMaps / "Other" / "Other.endmap";
    std::ofstream(other) << "someone else's map";
    flow.send("map.save_as\tOther");
    map = flow.reader->get<MapRow>(1);
    CHECK(map.saveConflict == other.string());
    CHECK(map.savedPath == mine.string());
    CHECK(flow.editor().noteKind == "error");
    CHECK(readFile(other) == "someone else's map");
    flow.send("map.save_as\tOther\treplace");
    map = flow.reader->get<MapRow>(1);
    CHECK(map.saveConflict.empty());
    CHECK(map.savedPath == other.string());
    CHECK(parsed(endMapChunks(other)).objects.size() == flow.objects().size());
    // Both are listed as user maps.
    std::vector<std::string> names;
    for (const auto& row: flow.reader->iterate<MapListRow>()) {
        if (row.source == "User maps") {
            names.push_back(row.name);
        }
    }
    CHECK(names == std::vector<std::string>{"Mine", "Other"});
}

TEST_CASE("Flow: a start waypoint renamed or moved keeps the store's start and color current") {
    Flow flow("flow-start-rename", 2);
    REQUIRE(flow.object(3)->start == 2);
    flow.send("selection.set\t3");
    flow.send("selection.property\twaypointName\tstring\tPlayer_5_Start");
    CHECK(flow.object(3)->start == 5);
    CHECK(flow.object(3)->color == int(startPositionColor(5)));
    flow.send("selection.property\twaypointName\tstring\tAmbush");
    CHECK(flow.object(3)->start == 0);
    CHECK(flow.object(3)->color == 0xFFFFFF);
    flow.send("map.undo");
    flow.send("map.undo");
    CHECK(flow.object(3)->start == 2);
    CHECK(flow.object(3)->color == int(startPositionColor(2)));
}

TEST_CASE("Flow: Save Map As writes one END map file; it opens into the same map and saves the same file again") {
    Flow flow("flow-end-map");
    const auto userMaps = flow.saved / "Maps";
    flow.send("maps.user\t" + argument(userMaps));
    flow.send("placement.template\tTestRock");
    flow.send("map.click_right\t10\t10\t");
    flow.send("mapobj.copy\tTestTree\tTestTreeRed");
    flow.send("mapobj.set\tTestTreeRed\tdisplay_name\tRed Tree");
    const auto layerIni = flow.reader->get<LayerRow>(1).iniText;
    REQUIRE_FALSE(layerIni.empty());
    const auto objectCount = flow.objects().size();

    flow.send("map.save_as\tMine");
    const auto mine = userMaps / "Mine" / "Mine.endmap";
    auto map = flow.reader->get<MapRow>(1);
    CHECK(map.savedPath == mine.string());
    CHECK_FALSE(map.edited);
    CHECK(flow.editor().note.rfind("Saved " + mine.string() + ". Warning: ", 0) == 0);
    // One file: no .map, preview, map.ini or map.str next to it.
    std::vector<std::string> files;
    for (const auto& entry: std::filesystem::directory_iterator(userMaps / "Mine")) {
        files.push_back(entry.path().filename().string());
    }
    CHECK(files == std::vector<std::string>{"Mine.endmap"});

    // Inside: the EA .map bytes the document writes, the layer's map.ini and strings, the preview.
    const auto content = endMapContent(mine);
    const auto eaBytes = endMapChunks(mine);
    parsed(eaBytes);
    CHECK(content.mapInfo.converterVersion == end_map::EaMapConverter::version);
    REQUIRE(content.mapIni.size() == 1);
    CHECK(std::string(content.mapIni.at(0).text.begin(), content.mapIni.at(0).text.end()) == layerIni);
    REQUIRE(content.mapStrings.size() == 1);
    CHECK(content.mapStrings.at(0).text == "Red Tree");
    REQUIRE(content.mapFiles.size() == 1);
    CHECK(content.mapFiles.at(0).name == "preview.tga");
    CHECK(content.mapFiles.at(0).bytes.size() == 18 + 512 * 512 * 4 + 26);
    // Listed with the user maps.
    std::vector<std::string> listed;
    for (const auto& row: flow.reader->iterate<MapListRow>()) {
        if (row.source == "User maps") {
            listed.push_back(row.path);
        }
    }
    CHECK(listed == std::vector<std::string>{mine.string()});

    // Opened again: the same objects and layer; saved again: the same file, byte for byte.
    flow.send("map.open\t" + argument(mine));
    map = flow.reader->get<MapRow>(1);
    REQUIRE(map.state == "ready");
    CHECK(map.name == "Mine");
    CHECK(flow.objects().size() == objectCount);
    const auto layer = flow.reader->get<LayerRow>(1);
    CHECK(layer.iniText == layerIni);
    CHECK(layer.stringsText.find("\"Red Tree\"") != std::string::npos);
    CHECK_FALSE(layer.edited);
    const auto before = readFile(mine);
    flow.send("map.save\t" + argument(mine));
    CHECK(readFile(mine) == before);
    // Opened from an END map, Save writes over it (like an opened .docx); saved elsewhere: the
    // same chunks.
    CHECK(map.savedPath == mine.string());
    CHECK(flow.save("again").objects.size() == parsed(eaBytes).objects.size());
    CHECK(endMapChunks(flow.saved / "again.endmap") == eaBytes);
    // An EA .map is never written.
    CHECK(flow.refused("map.save\t" + argument(flow.saved / "again.map")) == "error:bad_argument");
    CHECK_FALSE(std::filesystem::exists(flow.saved / "again.map"));

    // A damaged END map is refused with the reason.
    auto damaged = before;
    damaged.at(68) = 'X';
    const auto bad = flow.saved / "bad.endmap";
    std::ofstream(bad, std::ios::binary) << damaged;
    flow.send("map.open\t" + argument(bad));
    map = flow.reader->get<MapRow>(1);
    CHECK(map.state == "error");
    CHECK(map.message.find("not an END map") != std::string::npos);
}

namespace {
    struct PolygonRows {
        MapPolygonRow polygon;
        std::vector<std::array<int, 3>> points;
    };

    // The store's polygon triggers in file order, each with its points.
    std::vector<PolygonRows> polygonRows(Storage& reader) {
        using namespace sqlite_orm;
        std::vector<PolygonRows> rows;
        for (auto& polygon: reader.iterate<MapPolygonRow>(order_by(&MapPolygonRow::position))) {
            PolygonRows polygonRows{polygon, {}};
            for (const auto& point:
                 reader.iterate<MapPolygonPointRow>(where(c(&MapPolygonPointRow::triggerId) == polygon.triggerId),
                                                    order_by(&MapPolygonPointRow::position))) {
                polygonRows.points.push_back({point.x, point.y, point.z});
            }
            rows.push_back(std::move(polygonRows));
        }
        return rows;
    }

    int groundAt(float x, float y) {
        return int(std::floor(groundHeight(parsed(testMap()), x, y) + 0.5f));
    }
}

TEST_CASE("Polygon triggers: in the store with their kind, points and help") {
    Flow flow("polygons-store");
    auto rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 2);
    CHECK(rows.at(0).polygon.triggerId == 1);
    CHECK(rows.at(0).polygon.name == "Water Area 1");
    CHECK(rows.at(0).polygon.kind == "water");
    CHECK(rows.at(0).points == std::vector<std::array<int, 3>>{{0, 0, 7}, {20, 0, 7}, {20, 10, 7}, {0, 10, 7}});
    CHECK(rows.at(0).polygon.x1 == 20);
    CHECK(rows.at(1).polygon.kind == "area");
    CHECK(rows.at(1).polygon.pointCount == 3);
    CHECK_FALSE(rows.at(1).polygon.changed);
    CHECK(flow.reader->get<MapRow>(1).polygonCount == 2);
    // The "?" help of every term the clients show.
    std::vector<std::string> terms;
    for (const auto& term:
         flow.reader->iterate<PolygonTriggerTermRow>(sqlite_orm::order_by(&PolygonTriggerTermRow::id))) {
        CHECK_FALSE(term.help.empty());
        terms.push_back(term.term);
    }
    CHECK(terms == std::vector<std::string>{"polygon_trigger",
                                            "area",
                                            "water",
                                            "river",
                                            "river_start",
                                            "layer",
                                            "water_tool",
                                            "water_fill",
                                            "water_height",
                                            "id"});
    // The layer: off until shown, kept with no map.
    CHECK_FALSE(flow.editor().polygonsShown);
    flow.send("polygon.show\t1");
    CHECK(flow.editor().polygonsShown);
}

TEST_CASE("Polygon triggers: create, edit, rename and delete, one undo step each, refusals make none") {
    Flow flow("polygons-edit");
    const auto undoCount = [&] {
        return flow.reader->get<MapRow>(1).undoCount;
    };
    flow.send("polygon.create\tStrait\t0,0;20,0;20,15;0,15");
    auto rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 3);
    const auto& strait = rows.at(2);
    CHECK(strait.polygon.triggerId == 3);  // one past the largest id of the map
    CHECK(strait.polygon.name == "Strait");
    CHECK(strait.polygon.kind == "area");
    CHECK(strait.polygon.added);
    CHECK(strait.polygon.changed);
    CHECK(strait.points.at(2) == std::array<int, 3>{20, 15, groundAt(20, 15)});  // on the ground
    CHECK(flow.editor().polygonSelected);
    CHECK(flow.editor().polygon == 3);
    CHECK(flow.reader->get<MapRow>(1).lastPolygon == 3);
    CHECK(flow.reader->get<MapRow>(1).edited);
    CHECK(undoCount() == 1);

    // Refused, with a note and no step.
    const auto refusedNote = [&](const std::string& command) {
        CHECK(flow.refused(command).empty());  // read fine: refused when it runs
        CHECK(flow.editor().noteKind == "error");
        CHECK(undoCount() == 1);
        return flow.editor().note;
    };
    CHECK(refusedNote("polygon.create\tTwo\t0,0;10,0").find("three points") != std::string::npos);
    CHECK(refusedNote("polygon.create\tNot water\t0,0;10,0;10,10").find("in use") != std::string::npos);
    CHECK(refusedNote("polygon.create\tPlayer_1_Start\t0,0;10,0;10,10").find("waypoint") != std::string::npos);
    CHECK(refusedNote("polygon.rename\t3\tNot water").find("in use") != std::string::npos);
    CHECK(refusedNote("polygon.rename\t3\t").find("needs a name") != std::string::npos);
    CHECK(refusedNote("polygon.delete\t99") == "This map has no polygon trigger 99");
    CHECK(refusedNote("polygon.move_point\t3\t4\t1\t1").find("no point 4") != std::string::npos);
    CHECK(refusedNote("polygon.insert_point\t3\t5\t1\t1").find("0 to 4") != std::string::npos);
    CHECK(refusedNote("polygon.delete_point\t2\t0").find("three points") != std::string::npos);
    CHECK(refusedNote("polygon.points\t3\t1,1;2,2").find("three points") != std::string::npos);
    CHECK(flow.refused("polygon.create\tX\t0,0;oops") == "error:bad_argument");
    CHECK(flow.refused("polygon.move\tthree\t1\t1") == "error:bad_argument");
    CHECK(flow.refused("polygon.show\tyes") == "error:bad_argument");

    // Each edit: one step.
    flow.send("polygon.move_point\t3\t2\t25\t17");
    CHECK(polygonRows(*flow.reader).at(2).points.at(2) == std::array<int, 3>{25, 17, groundAt(25, 17)});
    CHECK(undoCount() == 2);
    flow.send("polygon.insert_point\t3\t4\t-5\t5");
    CHECK(polygonRows(*flow.reader).at(2).points.size() == 5);
    CHECK(polygonRows(*flow.reader).at(2).points.at(4)[0] == -5);
    CHECK(undoCount() == 3);
    flow.send("polygon.delete_point\t3\t4");
    CHECK(polygonRows(*flow.reader).at(2).points.size() == 4);
    CHECK(undoCount() == 4);
    flow.send("polygon.move\t3\t2.4\t-1.6");  // whole units, the heights stay
    rows = polygonRows(*flow.reader);
    CHECK(rows.at(2).points.at(0) == std::array<int, 3>{2, -2, groundAt(0, 0)});
    CHECK(undoCount() == 5);
    flow.send("polygon.rename\t3\tKharg");
    CHECK(polygonRows(*flow.reader).at(2).polygon.name == "Kharg");
    CHECK(flow.editor().note == "Renamed polygon trigger 'Strait' to 'Kharg'");
    CHECK(undoCount() == 6);
    // A water area keeps its height (WorldBuilder keeps a water polygon's z).
    flow.send("polygon.move_point\t1\t0\t1\t1");
    rows = polygonRows(*flow.reader);
    CHECK(rows.at(0).points.at(0) == std::array<int, 3>{1, 1, 7});
    CHECK(rows.at(0).polygon.changed);
    CHECK_FALSE(rows.at(0).polygon.added);
    CHECK(undoCount() == 7);
    flow.send("polygon.points\t2\t0,0;6,0;6,6;0,6");
    CHECK(polygonRows(*flow.reader).at(1).points.size() == 4);
    CHECK(undoCount() == 8);
    flow.send("polygon.delete\t2");
    CHECK(polygonRows(*flow.reader).size() == 2);
    CHECK(undoCount() == 9);

    // Undone back to the map as read: nothing purple, nothing added; redone again.
    for (int step = 0; step < 9; ++step) {
        flow.send("map.undo");
    }
    rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 2);
    CHECK_FALSE(rows.at(0).polygon.changed);
    CHECK_FALSE(rows.at(1).polygon.changed);
    CHECK_FALSE(flow.reader->get<MapRow>(1).edited);
    for (int step = 0; step < 9; ++step) {
        flow.send("map.redo");
    }
    rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 2);
    CHECK(rows.at(1).polygon.name == "Kharg");
    CHECK(rows.at(1).points.at(0) == std::array<int, 3>{2, -2, groundAt(0, 0)});
    // The water area's water in the store follows its points.
    const auto water = flow.reader->get_all<MapWaterRow>();
    REQUIRE(water.size() == 1);
    float first[3];
    std::memcpy(first, water.at(0).vertices.data(), sizeof(first));
    CHECK(first[0] == 1);
    CHECK(first[2] == 7);
}

TEST_CASE("Polygon triggers: saved into the END map's chunks, opened again the same") {
    Flow flow("polygons-save");
    const auto untouched = flow.saved / "untouched.endmap";
    flow.send("map.save\t" + argument(untouched));
    const auto untouchedBytes = endMapChunks(untouched);

    flow.send("polygon.create\tStrait\t0,0;20,0;20,15;0,15");
    flow.send("polygon.rename\t2\tKharg");
    auto saved = flow.save("areas");
    REQUIRE(saved.polygons.size() == 3);
    CHECK(saved.polygonsVersion == 4);
    CHECK(saved.polygons.at(1).name == "Kharg");
    CHECK(saved.polygons.at(1).id == 2);
    CHECK(saved.polygons.at(2).name == "Strait");
    CHECK(saved.polygons.at(2).id == 3);
    CHECK(saved.polygons.at(2).points.size() == 4);
    CHECK(saved.polygons.at(0).water);
    CHECK(saved.polygons.at(0).points.at(0) == std::array<std::int32_t, 3>{0, 0, 7});
    CHECK(saved.warnings.empty());
    // Opened again: the same polygon triggers, none of them purple (that is the map now).
    const auto before = polygonRows(*flow.reader);
    flow.send("map.open\t" + argument(flow.saved / "areas.endmap"));
    auto reopened = polygonRows(*flow.reader);
    REQUIRE(reopened.size() == 3);
    for (std::size_t i = 0; i < reopened.size(); ++i) {
        CHECK(reopened.at(i).polygon.name == before.at(i).polygon.name);
        CHECK(reopened.at(i).points == before.at(i).points);
        CHECK_FALSE(reopened.at(i).polygon.changed);
    }
    // A new one gets an id past the largest again.
    flow.send("polygon.create\t\t0,0;5,0;5,5");
    CHECK(polygonRows(*flow.reader).at(3).polygon.triggerId == 4);
    CHECK(polygonRows(*flow.reader).at(3).polygon.name == "Area 4");  // WorldBuilder's default name
    flow.send("map.undo");

    // Saved again over the END map it was opened from: the same chunk inside.
    const auto endMap = flow.saved / "areas.endmap";
    flow.send("map.save\t" + argument(endMap));
    flow.send("map.open\t" + argument(endMap));
    reopened = polygonRows(*flow.reader);
    REQUIRE(reopened.size() == 3);
    CHECK(reopened.at(2).polygon.name == "Strait");
    CHECK(reopened.at(2).points == before.at(2).points);

    // Every edit undone: the file is the untouched one again, byte for byte.
    flow.send("map.open\tmaps/test map/test map.map");
    flow.send("polygon.create\tStrait\t0,0;20,0;20,15;0,15");
    flow.send("polygon.move_point\t1\t0\t3\t3");
    flow.send("map.undo");
    flow.send("map.undo");
    const auto undone = flow.saved / "undone.endmap";
    flow.send("map.save\t" + argument(undone));
    CHECK(endMapChunks(undone) == untouchedBytes);
}

TEST_CASE("Polygon triggers: drawn with the polygon tool, picked, dragged and deleted on the map") {
    Flow flow("polygons-mouse");
    flow.send("selection.set\t1");  // an object selected while drawing: the new polygon trigger takes its place
    CHECK_FALSE(flow.editor().polygonsVisible);
    flow.send("placement.polygon");
    CHECK(flow.editor().tool == "polygon");
    // The tool draws the polygon triggers; the layer (the checkbox) stays as it was.
    CHECK(flow.editor().polygonsVisible);
    CHECK_FALSE(flow.editor().polygonsShown);
    flow.send("map.click_right\t0\t0\t\t2");
    flow.send("map.click_right\t20\t0\t\t2");
    CHECK(flow.editor().draftCount == 2);
    // Esc drops the drawing; drawn again.
    flow.send("edit.cancel");
    CHECK(flow.editor().draftCount == 0);
    CHECK(flow.reader->count<MapPolygonDraftRow>() == 0);
    flow.send("map.click_right\t0\t0\t\t2");
    flow.send("map.click_right\t20\t0\t\t2");
    flow.send("map.click_right\t20\t15\t\t2");
    CHECK(flow.reader->count<MapPolygonDraftRow>() == 3);
    flow.send("map.click_right\t0.5\t0.5\t\t2");  // on the first point: made
    auto rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 3);
    CHECK(rows.at(2).polygon.name == "Area 3");
    CHECK(rows.at(2).points.size() == 3);
    CHECK(flow.editor().draftCount == 0);
    CHECK(flow.editor().polygonSelected);
    CHECK(flow.editor().polygon == 3);
    CHECK(flow.selection().empty());
    CHECK(flow.reader->get<MapRow>(1).undoCount == 1);
    // An edit and its undo (the objects' selection pruned) keep the polygon trigger selected.
    flow.send("polygon.move\t3\t1\t0");
    flow.send("map.undo");
    CHECK(flow.editor().polygon == 3);

    // A press on its point drags the point: one step on release.
    flow.send("map.press\t20.5\t15.5\t\t\t2");
    CHECK(flow.editor().gesture == "press_polygon_point");
    CHECK(flow.editor().polygonPoint == 2);
    flow.send("map.drag\t22\t17");
    CHECK(flow.editor().gesture == "polygon_point");
    CHECK(flow.editor().dragX == Approx(1.5));
    CHECK(polygonRows(*flow.reader).at(2).points.at(2)[0] == 20);  // not moved until released
    flow.send("map.release\t");
    CHECK(polygonRows(*flow.reader).at(2).points.at(2)[0] == 22);  // 20 + 1.5, whole units
    CHECK(flow.reader->get<MapRow>(1).undoCount == 2);
    // On an edge: a point inserted there.
    flow.send("map.press\t10\t0.5\t\t\t2");
    CHECK(flow.editor().gesture == "press_polygon_insert");
    flow.send("map.release\t");
    rows = polygonRows(*flow.reader);
    CHECK(rows.at(2).points.size() == 4);
    CHECK(rows.at(2).points.at(1)[0] == 10);
    CHECK(flow.editor().polygonPoint == 1);
    // Delete removes the selected point, then (no point selected) the polygon trigger.
    flow.send("edit.delete");
    CHECK(polygonRows(*flow.reader).at(2).points.size() == 3);
    // Inside: the whole polygon moves.
    flow.send("map.press\t12\t5\t\t\t2");
    CHECK(flow.editor().gesture == "press_polygon_move");
    flow.send("map.drag\t13\t7");
    flow.send("map.release\t");
    CHECK(polygonRows(*flow.reader).at(2).points.at(0) == std::array<int, 3>{1, 2, groundAt(0, 0)});
    CHECK(flow.reader->get<MapRow>(1).undoCount == 5);
    // A click on the ground elsewhere: the polygon trigger there (drawn by the tool), or none.
    flow.send("map.press\t2\t8\t\t\t2");
    flow.send("map.release\t");
    CHECK(flow.editor().polygon == 1);  // the water area
    flow.send("map.press\t-8\t-8\t\t\t2");
    flow.send("map.release\t");
    CHECK_FALSE(flow.editor().polygonSelected);
    flow.send("polygon.select\t3");
    flow.send("edit.delete");
    CHECK(polygonRows(*flow.reader).size() == 2);
    CHECK_FALSE(flow.editor().polygonSelected);
    // Undo brings it back and selects it.
    flow.send("map.undo");
    CHECK(polygonRows(*flow.reader).size() == 3);
    CHECK(flow.editor().polygon == 3);
    // Selecting objects drops the polygon trigger's selection.
    flow.send("edit.select_all");
    CHECK_FALSE(flow.editor().polygonSelected);
    flow.send("polygon.select\t3\t1");
    CHECK(flow.selection().empty());
    CHECK(flow.editor().polygonPoint == 1);

    // Another tool with the layer off: not drawn any more, nothing of them selected.
    flow.send("placement.object");
    CHECK(flow.editor().tool == "object");
    CHECK_FALSE(flow.editor().polygonsVisible);
    CHECK_FALSE(flow.editor().polygonsShown);
    CHECK_FALSE(flow.editor().polygonSelected);
    flow.send("map.press\t2\t8\t\t\t2");
    flow.send("map.release\t");
    CHECK_FALSE(flow.editor().polygonSelected);  // a click does not pick what is not drawn
    // The layer on: drawn with any tool, a click picks one, leaving the polygon tool keeps it.
    flow.send("polygon.show\t1");
    CHECK(flow.editor().polygonsVisible);
    flow.send("map.press\t2\t8\t\t\t2");
    flow.send("map.release\t");
    CHECK(flow.editor().polygon == 1);
    flow.send("placement.polygon");
    flow.send("placement.waypoint");
    CHECK(flow.editor().polygonsVisible);
    CHECK(flow.editor().polygonsShown);
    CHECK(flow.editor().polygon == 1);
    flow.send("polygon.show\t0");
    CHECK_FALSE(flow.editor().polygonsVisible);
}

TEST_CASE("Water: water.area, water.height and water.fill write the water flag and the height on every point") {
    Flow flow("water-commands");
    const auto untouched = flow.saved / "untouched.endmap";
    flow.send("map.save\t" + argument(untouched));
    const auto untouchedBytes = endMapChunks(untouched);
    const auto undoCount = [&] {
        return flow.reader->get<MapRow>(1).undoCount;
    };
    const auto refusedNote = [&](const std::string& command) {
        CHECK(flow.refused(command).empty());  // read fine, refused by the map's rules
        CHECK(flow.editor().noteKind == "error");
        return flow.editor().note;
    };

    // A new water area: whole units, the height rounded to a whole unit on every point.
    flow.send("water.area\tSea\t6.4\tpolygon:0,0;20.4,0;20,15;0,15");
    auto rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 3);
    const auto& sea = rows.at(2);
    CHECK(sea.polygon.triggerId == 3);
    CHECK(sea.polygon.name == "Sea");
    CHECK(sea.polygon.kind == "water");
    CHECK(sea.polygon.water);
    CHECK(sea.polygon.added);
    CHECK(sea.points == std::vector<std::array<int, 3>>{{0, 0, 6}, {20, 0, 6}, {20, 15, 6}, {0, 15, 6}});
    CHECK(flow.editor().polygon == 3);  // selected
    CHECK(flow.editor().note == "Made water area 'Sea' (id 3, 4 points) at height 6");
    CHECK(flow.reader->count<MapWaterRow>() == 2);  // drawn as water
    CHECK(undoCount() == 1);
    // Again with the same name: its outline and height replaced, the same id, one more step.
    flow.send("water.area\tSea\t8\trect:0,0,30,20");
    rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 3);
    CHECK(rows.at(2).polygon.triggerId == 3);
    CHECK(rows.at(2).points == std::vector<std::array<int, 3>>{{0, 0, 8}, {30, 0, 8}, {30, 20, 8}, {0, 20, 8}});
    CHECK(undoCount() == 2);
    // The name of an area or a waypoint is not a water area's; three points or more.
    CHECK(refusedNote("water.area\tNot water\t5\trect:0,0,10,10").find("not a water area") != std::string::npos);
    CHECK(refusedNote("water.area\tPlayer_1_Start\t5\trect:0,0,10,10").find("waypoint") != std::string::npos);
    CHECK(refusedNote("water.area\tSea\t5\tpolygon:0,0;10,0").find("three points") != std::string::npos);
    CHECK(undoCount() == 2);

    // water.height: every point; the same height again does nothing.
    flow.send("water.height\tSea\t11.6");
    // The rows kept: a range-for over a temporary's member reads it after it is gone (seen with GCC 15).
    const auto raisedRows = polygonRows(*flow.reader);
    for (const auto& point: raisedRows.at(2).points) {
        CHECK(point.at(2) == 12);
    }
    CHECK(flow.editor().note == "Water area 'Sea' is at height 12 now");
    CHECK(undoCount() == 3);
    CHECK(flow.refused("water.height\tSea\t12").empty());
    CHECK(flow.editor().note == "Water area 'Sea' is at height 12 already");
    CHECK(undoCount() == 3);
    CHECK(refusedNote("water.height\tNot water\t5") == "This map has no water area 'Not water'");
    CHECK(refusedNote("water.height\tNowhere\t5") == "This map has no water area 'Nowhere'");
    flow.send("water.height\tWater Area 1\t9");
    CHECK(polygonRows(*flow.reader).at(0).points.at(3).at(2) == 9);
    CHECK(undoCount() == 4);

    // water.fill: the test map rises to the north-east (sample n is 2n steps); water at 10 covers the
    // samples below 10 units, the trace follows where it meets the ground.
    flow.send("water.fill\t\t0,0\t10");
    rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 4);
    const auto& lake = rows.at(3);
    CHECK(lake.polygon.name == "Water Area 4");  // WorldBuilder's name
    CHECK(lake.polygon.water);
    CHECK(lake.points.size() >= 3);
    for (const auto& point: lake.points) {
        CHECK(point.at(2) == 10);
    }
    CHECK(undoCount() == 5);
    CHECK(refusedNote("water.fill\tLake\t0,0\t3").find("above the water height 3") != std::string::npos);
    CHECK(refusedNote("water.fill\tLake\t500,500\t10").find("outside the map") != std::string::npos);
    CHECK(undoCount() == 5);

    // Saved: the water flag and the height on every point in the PolygonTriggers chunk.
    auto saved = flow.save("water");
    REQUIRE(saved.polygons.size() == 4);
    CHECK(saved.polygonsVersion == 4);
    CHECK(saved.polygons.at(2).name == "Sea");
    CHECK(saved.polygons.at(2).water);
    CHECK_FALSE(saved.polygons.at(2).river);
    CHECK(saved.polygons.at(2).points ==
          std::vector<std::array<std::int32_t, 3>>{{0, 0, 12}, {30, 0, 12}, {30, 20, 12}, {0, 20, 12}});
    CHECK(saved.polygons.at(3).water);
    for (const auto& point: saved.polygons.at(3).points) {
        CHECK(point.at(2) == 10);
    }
    CHECK(saved.polygons.at(0).points.at(0).at(2) == 9);
    CHECK(saved.warnings.empty());

    // Every step undone: the map's bytes as they were.
    for (int step = 0; step < 5; ++step) {
        flow.send("map.undo");
    }
    CHECK(undoCount() == 0);
    const auto undone = flow.saved / "undone.endmap";
    flow.send("map.save\t" + argument(undone));
    CHECK(endMapChunks(undone) == untouchedBytes);
}

TEST_CASE("Water: the water tool draws, fills and picks water areas") {
    Flow flow("water-tool");
    flow.send("terrain.tool\twater");
    CHECK(flow.editor().tool == "water");
    // The tool draws the water areas only; the polygon trigger layer stays off.
    CHECK(flow.editor().waterAreasVisible);
    CHECK_FALSE(flow.editor().polygonsVisible);
    CHECK(flow.editor().waterMode == "area");
    CHECK(flow.editor().waterHeight == 7);  // WorldBuilder's default
    flow.send("water.tool_height\t9.6");
    CHECK(flow.editor().waterHeight == 10);

    // Area: right clicks draw it, the first point again makes it, every point at the tool's height.
    flow.send("map.click_right\t0\t0\t\t2");
    flow.send("map.click_right\t20\t0\t\t2");
    flow.send("map.click_right\t20\t15\t\t2");
    CHECK(flow.editor().draftCount == 3);
    flow.send("map.click_right\t0.5\t0.5\t\t2");
    auto rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 3);
    CHECK(rows.at(2).polygon.name == "Water Area 3");
    CHECK(rows.at(2).polygon.water);
    CHECK(rows.at(2).points == std::vector<std::array<int, 3>>{{0, 0, 10}, {20, 0, 10}, {20, 15, 10}});
    CHECK(flow.editor().polygon == 3);
    CHECK(flow.reader->get<MapRow>(1).undoCount == 1);
    // A dragged point keeps the water's height.
    flow.send("map.press\t20.5\t15.5\t\t\t2");
    CHECK(flow.editor().gesture == "press_polygon_point");
    flow.send("map.drag\t25\t17");
    flow.send("map.release\t");
    CHECK(polygonRows(*flow.reader).at(2).points.at(2) == std::array<int, 3>{25, 17, 10});

    // Fill: a right click on wet ground traces a new one at the tool's height.
    flow.send("water.mode\tfill");
    CHECK(flow.editor().waterMode == "fill");
    flow.send("map.click_right\t0\t0\t\t2");
    rows = polygonRows(*flow.reader);
    REQUIRE(rows.size() == 4);
    CHECK(rows.at(3).polygon.name == "Water Area 4");
    for (const auto& point: rows.at(3).points) {
        CHECK(point.at(2) == 10);
    }
    CHECK(flow.editor().polygon == 4);
    CHECK(flow.reader->get<MapRow>(1).undoCount == 3);
    flow.send("water.tool_height\t2");
    CHECK(flow.refused("map.click_right\t0\t0\t\t2").empty());
    CHECK(flow.editor().noteKind == "error");  // dry at 2: nothing made
    CHECK(polygonRows(*flow.reader).size() == 4);

    // A click on the ground picks a water area, never an area (WorldBuilder's water tool picks water
    // only): (2, 2) is inside "Not water" (0,0 5,0 0,5) and the water areas.
    flow.send("map.press\t2\t2\t\t\t2");
    flow.send("map.release\t");
    REQUIRE(flow.editor().polygonSelected);
    CHECK(flow.editor().polygon != 2);
    // To the polygon tool: still drawn, still selected; to the object tool with the layer off: dropped.
    flow.send("polygon.select\t1");
    flow.send("placement.polygon");
    CHECK(flow.editor().polygon == 1);
    flow.send("terrain.tool\twater");
    CHECK(flow.editor().polygon == 1);  // a water area: drawn by the water tool
    flow.send("placement.object");
    CHECK_FALSE(flow.editor().polygonSelected);
    CHECK_FALSE(flow.editor().waterAreasVisible);
}

TEST_CASE("Water: the agent's read side, the water at a point and the cells under water") {
    Flow flow("water-read");
    // A sea over the whole map at 20: the test map's ground rises from 7.5 to 23.75 over the playable
    // area (3 x 2 cells), so its south and middle rows of samples are under it, the north row not.
    flow.send("water.area\tSea\t20\trect:-10,-10,40,30");
    const agent::StoreTerrainReader storeTerrainReader(*flow.reader);
    const auto wet = storeTerrainReader.terrainPoint(5, 5);
    REQUIRE(wet);
    REQUIRE(wet->terrainWater);
    CHECK(wet->terrainWater->name == "Sea");
    CHECK(wet->terrainWater->id == 3);
    CHECK(wet->terrainWater->height == 20);
    CHECK(wet->terrainWater->underwater);
    const auto dry = storeTerrainReader.terrainPoint(25, 19);
    REQUIRE(dry);
    REQUIRE(dry->terrainWater);
    CHECK_FALSE(dry->terrainWater->underwater);  // in the outline, the ground above the water: the coast
    // Where the sea and the lower "Water Area 1" (at 7) both hold the point, the higher one.
    CHECK(storeTerrainReader.terrainPoint(5, 5)->terrainWater->name == "Sea");

    const auto mapSnapshot =
        storeTerrainReader.mapSnapshot(agent::GetMapSnapshot{{agent::SnapshotLayer::water}, {}, {}});
    REQUIRE(mapSnapshot);
    CHECK(mapSnapshot->snapshotInfo.name == "Test Map");
    CHECK(mapSnapshot->snapshotInfo.width == 5);
    CHECK(mapSnapshot->snapshotInfo.playableX1 == 30);
    REQUIRE(mapSnapshot->water);
    REQUIRE(mapSnapshot->water->size() == 2);
    CHECK(mapSnapshot->water->at(0).name == "Water Area 1");
    CHECK(mapSnapshot->water->at(0).cellsUnderWater == 0);  // under the sea, which is higher
    CHECK(mapSnapshot->water->at(1).name == "Sea");
    CHECK(mapSnapshot->water->at(1).points.size() == 4);
    // Every playable cell has a corner under the sea (Pathfinder::classifyMapCell: CELL_WATER).
    CHECK(mapSnapshot->water->at(1).cellsUnderWater == 6);
    CHECK(mapSnapshot->cellsUnderWater == 6);
    // Lowered to 10: of the south row's samples (7.5, 8.75, 10, 11.25) the first two are under it, so the
    // two cells on them.
    flow.send("water.height\tSea\t10");
    const auto lower = storeTerrainReader.mapSnapshot(agent::GetMapSnapshot{{agent::SnapshotLayer::water}, {}, {}});
    REQUIRE(lower);
    CHECK(lower->cellsUnderWater == 2);
    CHECK_FALSE(storeTerrainReader.mapSnapshot({})->water.has_value());
}

TEST_CASE("Tools: picking another tool clears the hint of the one left") {
    Flow flow("tool-hints");
    flow.send("placement.polygon");
    CHECK(flow.editor().note.find("polygon trigger's points") != std::string::npos);
    flow.send("placement.object");
    CHECK(flow.editor().note.empty());
    flow.send("terrain.tool\twater");
    CHECK(flow.editor().note.find("water area's points") != std::string::npos);
    // The next tool's own hint replaces it.
    flow.send("placement.polygon");
    CHECK(flow.editor().note.find("polygon trigger's points") != std::string::npos);
    flow.send("terrain.tool\twater");
    flow.send("placement.waypoint");
    CHECK(flow.editor().note.empty());
    // A note of the same tool stays: an error while drawing.
    flow.send("placement.polygon");
    flow.send("map.click_right\t0\t0\t\t2");
    CHECK_FALSE(flow.editor().note.empty());
}

TEST_CASE("Heights: a stroke with the mouse raises the ground, one undo step, the view and objects follow") {
    Flow flow("heights-stroke");
    const auto untouched = flow.saved / "untouched.endmap";
    flow.send("map.save\t" + argument(untouched));
    const auto untouchedBytes = endMapChunks(untouched);
    const auto map = [&] {
        return flow.reader->get<MapRow>(1);
    };
    const auto heightAt = [&](int x, int y) {
        return int(std::uint8_t(map().heights.at(std::size_t(y * 5 + x))));
    };
    const auto treeZ = [&] {
        return flow.object(1)->z;
    };
    const auto openedRevision = map().terrainRevision;
    const auto treeBefore = treeZ();
    // The tool and its settings, in world units in the store (whole samples, whole steps).
    flow.send("terrain.tool\traise");
    CHECK(flow.editor().tool == "raise");
    CHECK(flow.editor().note.find("Press and drag") == 0);
    flow.send("terrain.brush\tround\t21\t0");
    flow.send("terrain.strength\t2.4");
    CHECK(flow.editor().brushShape == "round");
    CHECK(flow.editor().brushWidth == 20);
    CHECK(flow.editor().brushFeather == 0);
    CHECK(flow.editor().heightStrength == 2.5);  // 4 steps
    CHECK(flow.editor().heightTarget == 10);  // WorldBuilder's 16 steps
    CHECK(map().undoCount == 0);

    // The press applies the brush at once (the test map: sample (x, y) is 2 (5 y + x) steps); width 2 is
    // centered on sample (2, 2) and is full on it and its west and south neighbours (the box of 2).
    flow.send("map.press\t10\t10\t\t");
    CHECK(flow.editor().gesture == "brush");
    CHECK(heightAt(2, 2) == 28);
    CHECK(heightAt(1, 2) == 26);
    CHECK(heightAt(2, 1) == 18);
    CHECK(heightAt(3, 2) == 26);  // outside the box
    CHECK(map().undoCount == 0);  // the step closes at the release
    CHECK(map().terrainRevision > openedRevision);
    const auto strokeRevision = map().terrainRevision;
    using namespace sqlite_orm;
    CHECK(flow.reader->count<MapTerrainRow>(where(c(&MapTerrainRow::revision) == strokeRevision)) == 1);
    CHECK(treeZ() != treeBefore);  // the tree stays 2 above the ground
    // At (15, 5) the ground is between samples (2..3, 1..2): two of the four corners 2.5 higher, a quarter each.
    CHECK(treeZ() == Approx(treeBefore + 1.25));
    flow.send("map.release\t");
    CHECK(flow.editor().gesture.empty());
    CHECK(map().undoCount == 1);
    CHECK(flow.editor().note.find("Raise: 3 samples changed (+2.5 world units)") == 0);
    const agent::StoreTerrainReader storeTerrainReader(*flow.reader);
    CHECK(storeTerrainReader.terrainPoint(10, 10)->groundHeight == Approx(28.0 * 0.625));

    // Undone: the heights, the view's chunk and the tree as they were; the file's bytes too.
    flow.send("map.undo");
    CHECK(map().undoCount == 0);
    CHECK(heightAt(2, 2) == 24);
    CHECK(map().terrainRevision > strokeRevision);
    CHECK(flow.reader->count<MapTerrainRow>(where(c(&MapTerrainRow::revision) == map().terrainRevision)) == 1);
    CHECK(treeZ() == Approx(treeBefore));
    const auto undone = flow.saved / "undone.endmap";
    flow.send("map.save\t" + argument(undone));
    CHECK(endMapChunks(undone) == untouchedBytes);
    flow.send("map.redo");
    CHECK(heightAt(2, 2) == 28);
    flow.send("map.undo");

    // The ramp tool: the press and the release are its ends, one step at the release.
    flow.send("terrain.tool\tramp");
    flow.send("terrain.ramp_width\t25");
    CHECK(flow.editor().rampWidth == 25);
    flow.send("map.press\t0\t10\t\t");
    flow.send("map.drag\t30\t10");
    CHECK(flow.editor().gesture == "ramp");
    CHECK(flow.editor().rampActive);
    CHECK(flow.editor().rampX1 == 30);
    flow.send("map.release\t");
    CHECK_FALSE(flow.editor().rampActive);
    CHECK(map().undoCount == 1);
    CHECK(flow.editor().note.find("Ramp: ") == 0);
    flow.send("map.undo");

    // A shape command: one step; the agent reads the heights and the passability.
    flow.send("terrain.height\trect:-10,-10,40,30\tset\t40\t0");
    CHECK(map().undoCount == 1);
    CHECK(heightAt(0, 0) == 64);
    CHECK(heightAt(4, 3) == 64);
    CHECK(flow.editor().note.find("Height: 20 samples changed") == 0);
    flow.send("terrain.height\tdisc:10,10,1\traise\t12.5\t0");  // one sample 20 steps up: its four cells cliffs
    CHECK(heightAt(2, 2) == 84);
    CHECK(flow.editor().note.find("4 cells became impassable") != std::string::npos);
    const auto snapshot = storeTerrainReader.mapSnapshot(
        agent::GetMapSnapshot{{agent::SnapshotLayer::heights, agent::SnapshotLayer::passability}, 1, {}});
    REQUIRE(snapshot);
    REQUIRE(snapshot->heights);
    CHECK(snapshot->heights->columns == 3);
    CHECK(snapshot->heights->rows == 2);
    CHECK(snapshot->heights->highest.at(0) == 52.5);  // the cell at (0, 0) has the raised sample (2, 2)
    CHECK(snapshot->heights->lowest.at(2) == 40);
    REQUIRE(snapshot->passability);
    CHECK(snapshot->passability->rows == std::vector<std::string>{"##.", "##."});
    CHECK(snapshot->passability->cliffCells == 4);
    CHECK(snapshot->passability->clearCells == 2);
    // Refused shape commands make no step; the settings work without a map step.
    CHECK(flow.refused("terrain.height\tdisc:5000,5000,10\tset\t5").empty());
    CHECK(flow.editor().noteKind == "error");
    CHECK(map().undoCount == 2);
    flow.send("map.undo");
    flow.send("map.undo");
    const auto again = flow.saved / "again.endmap";
    flow.send("map.save\t" + argument(again));
    CHECK(endMapChunks(again) == untouchedBytes);
}
