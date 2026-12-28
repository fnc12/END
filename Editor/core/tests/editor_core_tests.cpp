#include "editor_core.h"
#include "end_editor/editor_core_c.h"
#include "game_data.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <map>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    void makeGameFolder(const std::filesystem::path& folder) {
        // "!" sorts first, so this archive wins over Base.big for the same path.
        writeBig(folder / "!Patch.big", {{"Data\\INI\\Object\\Ships.ini", "Object Ship\n  Side = Patched\nEnd\n"}});
        writeBig(folder / "Base.big",
                 {{"Data\\INI\\Object\\Ships.ini", "Object Ship\n  Side = Old\nEnd\n"},
                  {"Data\\INI\\Object\\Tanks.ini", "Object Tank\n  Side = America\nEnd\nObject Tank2\nEnd\n"},
                  {"Data\\INI\\Weapon.ini", "Object NotAnObject\nEnd\n"},  // not an object file
                  {"Data\\INI\\Default\\Object.ini", "Object DefaultThing\nEnd\n"}});
        std::filesystem::create_directories(folder / "Data" / "INI" / "Object");
        std::ofstream(folder / "Data" / "INI" / "Object" / "Tanks.ini") << "Object LooseTank\n  Side = China\nEnd\n";
    }
}

TEST_CASE("Object INI paths") {
    CHECK(isObjectIniPath("data/ini/object/americavehicle.ini"));
    CHECK(isObjectIniPath("data/ini/default/object.ini"));
    CHECK_FALSE(isObjectIniPath("data/ini/weapon.ini"));
    CHECK_FALSE(isObjectIniPath("data/ini/object/readme.txt"));
}

TEST_CASE("Game folder scan: loose files win, then archives in name order") {
    const TemporaryFolder temporaryFolder("scan");
    const auto& folder = temporaryFolder.path();
    makeGameFolder(folder);
    const auto scan = scanGameData(folder);
    CHECK(scan.error.empty());
    CHECK(scan.archiveCount == 2);
    CHECK(scan.iniFileCount == 3);  // ships (patch), tanks (loose), default object

    std::map<std::string, std::string> sides;
    for (const auto& object: scan.objects) {
        sides[object.name] = object.side;
    }
    CHECK(sides.size() == 3);
    CHECK(sides["Ship"] == "Patched");
    CHECK(sides["LooseTank"] == "China");
    CHECK(sides.count("DefaultThing") == 1);
    CHECK(sides.count("Tank") == 0);  // the loose Tanks.ini replaces the archived one
}

TEST_CASE("Game folder scan errors") {
    CHECK_FALSE(scanGameData("/no/such/folder").error.empty());
    const TemporaryFolder temporaryFolder("empty");
    CHECK_FALSE(scanGameData(temporaryFolder.path()).error.empty());
}

TEST_CASE("makeStorage", "[sync_schema]") {
    // A store an older editor wrote, before map_objects had side and hidden and map_editor had side_shown, and
    // before the tables of a map's slot rules:
    // sync_schema adds the columns with their defaults and keeps the rows (a NOT NULL column without a
    // default cannot be added, and sqlite_orm would drop the table and make it again, empty).
    TemporaryFolder temporaryFolder("old-store");
    const auto path = (temporaryFolder.path() / "store.sqlite").string();
    {
        using namespace sqlite_orm;
        auto oldStorage = make_storage(path,
                                       make_table("map_objects",
                                                  make_column("id", &MapObjectRow::id, primary_key()),
                                                  make_column("template_name", &MapObjectRow::templateName),
                                                  make_column("kind", &MapObjectRow::kind),
                                                  make_column("x", &MapObjectRow::x),
                                                  make_column("y", &MapObjectRow::y),
                                                  make_column("z", &MapObjectRow::z),
                                                  make_column("height", &MapObjectRow::height),
                                                  make_column("angle", &MapObjectRow::angle),
                                                  make_column("flags", &MapObjectRow::flags),
                                                  make_column("model_id", &MapObjectRow::modelId),
                                                  make_column("owner", &MapObjectRow::owner),
                                                  make_column("color", &MapObjectRow::color),
                                                  make_column("start", &MapObjectRow::start),
                                                  make_column("scale", &MapObjectRow::scale),
                                                  make_column("tint_r", &MapObjectRow::tintR),
                                                  make_column("tint_g", &MapObjectRow::tintG),
                                                  make_column("tint_b", &MapObjectRow::tintB)),
                                       make_table("map_editor",
                                                  make_column("id", &MapEditorRow::id, primary_key()),
                                                  make_column("tool", &MapEditorRow::tool),
                                                  make_column("template_name", &MapEditorRow::templateName),
                                                  make_column("road_type", &MapEditorRow::roadType),
                                                  make_column("team", &MapEditorRow::team),
                                                  make_column("angle", &MapEditorRow::angle),
                                                  make_column("picker", &MapEditorRow::picker),
                                                  make_column("pending", &MapEditorRow::pending),
                                                  make_column("pending_x", &MapEditorRow::pendingX),
                                                  make_column("pending_y", &MapEditorRow::pendingY),
                                                  make_column("road_start", &MapEditorRow::roadStart),
                                                  make_column("road_x", &MapEditorRow::roadX),
                                                  make_column("road_y", &MapEditorRow::roadY),
                                                  make_column("gesture", &MapEditorRow::gesture),
                                                  make_column("drag_dx", &MapEditorRow::dragX),
                                                  make_column("drag_dy", &MapEditorRow::dragY),
                                                  make_column("note", &MapEditorRow::note),
                                                  make_column("note_kind", &MapEditorRow::noteKind),
                                                  make_column("note_serial", &MapEditorRow::noteSerial),
                                                  make_column("selection_revision", &MapEditorRow::selectionRevision),
                                                  make_column("selection_count", &MapEditorRow::selectionCount),
                                                  make_column("clipboard_count", &MapEditorRow::clipboardCount),
                                                  make_column("polygons_shown", &MapEditorRow::polygonsShown),
                                                  make_column("polygons_visible", &MapEditorRow::polygonsVisible),
                                                  make_column("polygon_selected", &MapEditorRow::polygonSelected),
                                                  make_column("polygon", &MapEditorRow::polygon),
                                                  make_column("polygon_point", &MapEditorRow::polygonPoint),
                                                  make_column("polygon_press_x", &MapEditorRow::polygonPressX),
                                                  make_column("polygon_press_y", &MapEditorRow::polygonPressY),
                                                  make_column("draft_count", &MapEditorRow::draftCount),
                                                  make_column("water_areas_visible", &MapEditorRow::waterAreasVisible),
                                                  make_column("water_mode", &MapEditorRow::waterMode),
                                                  make_column("water_height", &MapEditorRow::waterHeight),
                                                  make_column("brush_shape", &MapEditorRow::brushShape),
                                                  make_column("brush_width", &MapEditorRow::brushWidth),
                                                  make_column("brush_feather", &MapEditorRow::brushFeather),
                                                  make_column("height_strength", &MapEditorRow::heightStrength),
                                                  make_column("height_target", &MapEditorRow::heightTarget),
                                                  make_column("smooth_rate", &MapEditorRow::smoothRate),
                                                  make_column("smooth_radius", &MapEditorRow::smoothRadius),
                                                  make_column("ramp_width", &MapEditorRow::rampWidth),
                                                  make_column("ramp_active", &MapEditorRow::rampActive),
                                                  make_column("ramp_x0", &MapEditorRow::rampX0),
                                                  make_column("ramp_y0", &MapEditorRow::rampY0),
                                                  make_column("ramp_x1", &MapEditorRow::rampX1),
                                                  make_column("ramp_y1", &MapEditorRow::rampY1),
                                                  make_column("texture", &MapEditorRow::texture),
                                                  make_column("passability_mode", &MapEditorRow::passabilityMode),
                                                  make_column("passability_shown", &MapEditorRow::passabilityShown),
                                                  make_column("passability_visible", &MapEditorRow::passabilityVisible),
                                                  make_column("revision", &MapEditorRow::revision)));
        oldStorage.sync_schema();
        MapObjectRow mapObjectRow;
        mapObjectRow.id = 7;
        mapObjectRow.templateName = "AmericaBarracks";
        mapObjectRow.kind = "object";
        oldStorage.replace(mapObjectRow);
        MapEditorRow mapEditorRow;
        mapEditorRow.tool = "select";
        oldStorage.replace(mapEditorRow);
    }

    auto storage = makeStorage(path);
    const auto results = storage.sync_schema();
    CHECK(results.at("map_objects") == sqlite_orm::sync_schema_result::new_columns_added);
    CHECK(results.at("map_editor") == sqlite_orm::sync_schema_result::new_columns_added);
    // The tables of a map's slot rules are new: made empty, nothing else changed.
    CHECK(results.at("map_slot_rules") == sqlite_orm::sync_schema_result::new_table_created);
    CHECK(results.at("map_rules") == sqlite_orm::sync_schema_result::new_table_created);
    CHECK(results.at("map_slot_rules_check") == sqlite_orm::sync_schema_result::new_table_created);
    CHECK(storage.count<end_map::MapSlotRow>() == 0);
    const auto mapObjectRow = storage.get_pointer<MapObjectRow>(7);
    REQUIRE(mapObjectRow != nullptr);
    CHECK(mapObjectRow->templateName == "AmericaBarracks");
    CHECK(mapObjectRow->side.empty());
    CHECK_FALSE(mapObjectRow->hidden);
    const auto mapEditorRow = storage.get_pointer<MapEditorRow>(1);
    REQUIRE(mapEditorRow != nullptr);
    CHECK(mapEditorRow->tool == "select");
    CHECK(mapEditorRow->sideShown.empty());
}

// A unique scenario the per-function case does not cover: a store an editor wrote before map_slot_rules had
// starting_money. sync_schema adds the column with its default ("", the lobby's money) and keeps the slot rows.
TEST_CASE("makeStorage", "[sync_schema][starting_money]") {
    TemporaryFolder temporaryFolder("old-slot-rules-store");
    const auto path = (temporaryFolder.path() / "store.sqlite").string();
    {
        using namespace sqlite_orm;
        auto oldStorage =
            make_storage(path,
                         make_table("map_slot_rules",
                                    make_column("position", &end_map::MapSlotRow::position, primary_key()),
                                    make_column("controller", &end_map::MapSlotRow::controller),
                                    make_column("controller_locked", &end_map::MapSlotRow::controllerLocked),
                                    make_column("factions", &end_map::MapSlotRow::factions),
                                    make_column("faction_hidden", &end_map::MapSlotRow::factionHidden),
                                    make_column("difficulty", &end_map::MapSlotRow::difficulty),
                                    make_column("difficulty_locked", &end_map::MapSlotRow::difficultyLocked),
                                    make_column("start_positions", &end_map::MapSlotRow::startPositions),
                                    make_column("teams", &end_map::MapSlotRow::teams),
                                    make_column("starting_objects", &end_map::MapSlotRow::startingObjects)));
        oldStorage.sync_schema();
        end_map::MapSlotRow mapSlotRow;
        mapSlotRow.position = 0;
        mapSlotRow.controller = "human";
        mapSlotRow.startingObjects = "none";
        oldStorage.replace(mapSlotRow);
    }

    auto storage = makeStorage(path);
    const auto results = storage.sync_schema();
    CHECK(results.at("map_slot_rules") == sqlite_orm::sync_schema_result::new_columns_added);
    const auto mapSlotRow = storage.get_pointer<end_map::MapSlotRow>(0);
    REQUIRE(mapSlotRow != nullptr);
    CHECK(mapSlotRow->controller == "human");
    CHECK(mapSlotRow->startingObjects == "none");
    CHECK(mapSlotRow->startingMoney.empty());
}

TEST_CASE("EditorCore writes the store a client reads") {
    const TemporaryFolder temporaryFolder("core");
    const auto& folder = temporaryFolder.path();
    makeGameFolder(folder);
    const auto dbPath = (folder / "store.sqlite").string();

    EditorCore core(dbPath);
    auto status = [&] {
        auto storage = makeStorage(dbPath);  // a second connection, like the client's
        return storage.get<StatusRow>(1);
    };
    CHECK(status().state == "idle");

    CHECK(core.send("game.open") == "error:missing_argument");
    CHECK(core.send("no.such.command") == "error:unknown_command");
    REQUIRE(core.send("game.open\t" + argument(folder)).empty());
    CHECK(status().state == "loading");
    const auto loadingRevision = status().revision;

    core.update();
    const auto ready = status();
    CHECK(ready.state == "ready");
    CHECK(ready.objectCount == 3);
    CHECK(ready.gameDir == folder.string());
    CHECK(ready.revision > loadingRevision);

    auto reader = makeStorage(dbPath);
    CHECK(reader.count<ObjectRow>() == 3);

    // Opening a folder without data replaces the list and reports the error.
    REQUIRE(core.send("game.open\t" + argument(folder / "nothing")).empty());
    core.update();
    CHECK(status().state == "error");
    CHECK(reader.count<ObjectRow>() == 0);
}

TEST_CASE("C ABI") {
    const TemporaryFolder temporaryFolder("c-abi");
    const auto& folder = temporaryFolder.path();
    makeGameFolder(folder);
    const auto dbPath = (folder / "store.sqlite").string();

    CHECK(std::string(end_editor_send("game.open\tx")) == "error:not_initialized");
    REQUIRE(end_editor_initialize(dbPath.c_str()));
    CHECK_FALSE(end_editor_initialize(dbPath.c_str()));
    CHECK(std::string(end_editor_db_path()) == dbPath);
    CHECK(std::string(end_editor_send(nullptr)) == "error:null_command");
    CHECK(std::string(end_editor_send(("game.open\t" + argument(folder)).c_str())).empty());
    end_editor_update();
    end_editor_shutdown();
    CHECK(std::string(end_editor_db_path()).empty());

    auto reader = makeStorage(dbPath);
    CHECK(reader.get<StatusRow>(1).state == "ready");
}
