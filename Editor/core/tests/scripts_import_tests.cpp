// scripts.import (WorldBuilder's Script dialog Import) and map.ini.set on made-up maps and script files:
// the scripts and groups in front of the player's own, the teams after the map's, the names moved to the
// map's table of contents, the refusals that leave the map as it was, one undo step back to the exact
// bytes; and through the C ABI as a client sends them, the store's scripts and players, a map.ini object
// placed at once. No game data is needed.
#include "end_editor/editor_core_c.h"
#include "map_document.h"
#include "map_file.h"
#include "scripts_import/scripts_file_reader.h"
#include "scripts_import/scripts_importer.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_commands.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    void sidePlayer(ChunkWriter& w, const std::string& name) {
        w.dict({{"playerName", 3, 0, 0, name}, {"playerDisplayName", 4, 0, 0, name.empty() ? "Neutral" : name}});
        w.body.u32(0);  // build list
    }

    // A script: name, flags, delay; a condition with a name key and an action with a name key.
    void script(ChunkWriter& w, const std::string& name) {
        w.open("Script", 2);
        w.ascii(name).ascii("").ascii("").ascii("");
        w.body.u8(1).u8(0).u8(1).u8(1).u8(1).u8(0).u32(0);
        w.open("OrCondition", 1);
        w.open("Condition", 4);
        w.body.u32(1).u32((w.id("CONDITION_TRUE") << 8) | 3).u32(0);
        w.close();
        w.close();
        w.open("ScriptAction", 2);
        w.body.u32(0).u32((w.id("DEBUG_MESSAGE_BOX") << 8) | 3).u32(1);
        w.body.u32(2).u32(0).f32(0);  // a TEXT parameter
        w.ascii("hello " + name);
        w.close();
        w.close();
    }

    void group(ChunkWriter& w, const std::string& name, const std::string& inner) {
        w.open("ScriptGroup", 2);
        w.ascii(name);
        w.body.u8(1).u8(0);
        script(w, inner);
        w.close();
    }

    // Neutral and PlyrRed with the team teamPlyrRed; PlyrRed's list has the script "Old" and the group
    // "OldGroup" unless `empty`.
    std::string mapWithSides(bool empty) {
        return testMap(1, [empty](ChunkWriter& w) {
            w.body.u32(2);
            sidePlayer(w, "");
            sidePlayer(w, "PlyrRed");
            w.body.u32(1);
            w.dict({{"teamName", 3, 0, 0, "teamPlyrRed"}, {"teamOwner", 3, 0, 0, "PlyrRed"}});
            w.open("PlayerScriptsList", 1);
            w.open("ScriptList", 1).close();
            w.open("ScriptList", 1);
            if (!empty) {
                script(w, "Old");
                group(w, "OldGroup", "OldInner");
            }
            w.close();
            w.close();
        });
    }

    // A script file as WorldBuilder's export writes it: a list for `player`, two teams (`owner`'s
    // teamNew and the map's teamPlyrRed), the empty objects, polygon triggers and waypoint links.
    std::string scriptsFile(const std::string& player, const std::string& owner, int objects = 0) {
        ChunkWriter w;
        w.id("Padding");  // other ids than the map's
        w.open("PlayerScriptsList", 1);
        w.open("ScriptList", 1);
        script(w, "New1");
        script(w, "New2");
        group(w, "[END additions] ships", "Inner");
        w.close();
        w.close();
        w.open("ScriptsPlayers", 2);
        w.body.u32(0).u32(1);
        w.ascii(player);
        w.close();
        w.open("ObjectsList", 3);
        for (int i = 0; i < objects; ++i) {
            w.open("Object", 3);
            w.body.floats({0, 0, 0, 0}).u32(0);
            w.ascii("TestTree");
            w.dict({});
            w.close();
        }
        w.close();
        w.open("PolygonTriggers", 3);
        w.body.u32(0);
        w.close();
        w.open("ScriptTeams", 1);
        w.dict({{"teamName", 3, 0, 0, "teamNew"}, {"teamOwner", 3, 0, 0, owner}, {"teamMaxInstances", 1, 3}});
        w.dict({{"teamName", 3, 0, 0, "teamPlyrRed"}, {"teamOwner", 3, 0, 0, "PlyrRed"}});
        w.close();
        w.open("WaypointsList", 1);
        w.body.u32(0);
        w.close();
        return w.file();
    }

    MapFile parsed(const std::string& bytes) {
        MapFile map;
        std::string error;
        REQUIRE(parseMap(bytes, map, error));
        return map;
    }

    std::vector<std::string> entryNames(const ScriptList& list) {
        std::vector<std::string> names;
        for (const auto& entry: list.entries) {
            if (const auto* s = std::get_if<Script>(&entry)) {
                names.push_back(s->name);
            } else if (const auto* g = std::get_if<ScriptGroup>(&entry)) {
                names.push_back("group " + g->name);
            }
        }
        return names;
    }

    std::vector<std::string> teamNames(const MapFile& map) {
        std::vector<std::string> names;
        for (const auto& team: map.teams) {
            names.push_back(std::string(findDictValue(team, "teamName")->text()));
        }
        return names;
    }

    ScriptsImportOutcome importInto(MapDocument& document, const std::string& file, std::string_view player = "") {
        return ScriptsImporter().importFile(ScriptsFileReader().read(file), player, document);
    }
}

TEST_CASE("Scripts import: in front of the player's own, teams after the map's, one undo step") {
    const auto bytes = mapWithSides(false);
    MapDocument document(parsed(bytes));
    const auto outcome = importInto(document, scriptsFile("PlyrRed", "PlyrRed"));
    INFO(outcome.note);
    REQUIRE(outcome.done);
    CHECK(outcome.note ==
          "Imported 2 scripts and 1 script group for 1 player, 1 team (1 team skipped: the map has them already)");
    CHECK(document.lastChangedSidesList());
    CHECK(document.undoCount() == 1);
    // WorldBuilder's order: the imported scripts first, then the list's own, groups likewise.
    CHECK(entryNames(document.map().scripts.lists.at(1)) ==
          std::vector<std::string>{"New1", "New2", "Old", "group [END additions] ships", "group OldGroup"});
    CHECK(entryNames(document.map().scripts.lists.at(0)).empty());
    CHECK(teamNames(document.map()) == std::vector<std::string>{"teamPlyrRed", "teamNew"});

    // Saved and read again: the names resolve through the map's own table.
    const auto saved = parsed(document.save());
    CHECK(saved.warnings.empty());
    CHECK(saved.scripts.problems.empty());
    const auto& list = saved.scripts.lists.at(1);
    CHECK(entryNames(list) == entryNames(document.map().scripts.lists.at(1)));
    const auto& first = std::get<Script>(list.entries.at(0));
    CHECK(first.conditions.at(0).conditions.at(0).storedName == "CONDITION_TRUE");
    CHECK(first.actions.at(0).storedName == "DEBUG_MESSAGE_BOX");
    CHECK(std::get<ScriptParameter::Plain>(first.actions.at(0).parameters.at(0).value).text == "hello New1");
    const auto& inner = std::get<ScriptGroup>(list.entries.at(3)).scripts.at(0);
    CHECK(inner.name == "Inner");
    CHECK(inner.actions.at(0).storedName == "DEBUG_MESSAGE_BOX");
    CHECK(teamNames(saved) == std::vector<std::string>{"teamPlyrRed", "teamNew"});
    CHECK(findDictValue(saved.teams.at(1), "teamMaxInstances")->toString() == "3");
    // The other chunks as they were.
    CHECK(saved.objects.size() == parsed(bytes).objects.size());

    // Undone: the exact bytes; redone: the import again.
    REQUIRE(document.undo());
    CHECK(document.lastChangedSidesList());
    CHECK(document.save() == bytes);
    CHECK(teamNames(document.map()) == std::vector<std::string>{"teamPlyrRed"});
    REQUIRE(document.redo());
    CHECK(entryNames(document.map().scripts.lists.at(1)).size() == 5);
}

TEST_CASE("Scripts import: a map without groups gets the names it lacks in its table of contents") {
    const auto bytes = mapWithSides(true);
    REQUIRE(bytes.find("ScriptGroup") == std::string::npos);
    MapDocument document(parsed(bytes));
    REQUIRE(importInto(document, scriptsFile("PlyrRed", "PlyrRed")).done);
    const auto saved = document.save();
    CHECK(saved.find("ScriptGroup") != std::string::npos);
    const auto map = parsed(saved);
    CHECK(entryNames(map.scripts.lists.at(1)) ==
          std::vector<std::string>{"New1", "New2", "group [END additions] ships"});
    REQUIRE(document.undo());
    CHECK(document.save() == bytes);
}

TEST_CASE("Scripts import: refusals leave the map as it was") {
    const auto bytes = mapWithSides(false);
    MapDocument document(parsed(bytes));

    auto outcome = importInto(document, scriptsFile("PlyrRed", "PlyrBlue"));
    CHECK(outcome.refused);
    CHECK(outcome.note ==
          "scripts.import: the team \"teamNew\" belongs to the player \"PlyrBlue\", which the map does not have");
    outcome = importInto(document, scriptsFile("PlyrBlue", "PlyrRed"));
    CHECK(outcome.refused);
    CHECK(outcome.note == "scripts.import: the map has no player \"PlyrBlue\" for the file's scripts");
    outcome = importInto(document, scriptsFile("PlyrRed", "PlyrRed", 1));
    CHECK(outcome.refused);
    CHECK(outcome.note.find("not supported yet") != std::string::npos);
    outcome = importInto(document, scriptsFile("**SELECTION**", "PlyrRed"));
    CHECK(outcome.refused);
    CHECK(outcome.note.find("name the player") != std::string::npos);
    CHECK(document.undoCount() == 0);
    CHECK(document.save() == bytes);

    // A selection given to a player.
    outcome = importInto(document, scriptsFile("**SELECTION**", "PlyrRed"), "PlyrRed");
    CHECK(outcome.done);
}

TEST_CASE("Scripts import and map.ini.set through the C ABI: the store's scripts and teams, a map object placed") {
    TemporaryFolder temporaryFolder("end-editor-scripts-import");
    const auto folder = temporaryFolder.path();
    writeBig(folder / "MapsZH.big", {{"Maps\\Sides\\Sides.map", refPack(mapWithSides(false))}});
    writeBig(folder / "INIZH.big",
             {{"Data\\INI\\Object\\Test.ini", "Object TestTank\n  Side = America\n  KindOf = VEHICLE\nEnd\n"},
              {"Data\\INI\\Default\\Object.ini",
               "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"}});
    {
        std::ofstream file(folder / "ships.scb", std::ios::binary);
        file << scriptsFile("PlyrRed", "PlyrRed");
    }
    const auto dbPath = (folder / "store.sqlite").string();
    REQUIRE(end_editor_initialize(dbPath.c_str()));
    auto reader = makeStorage(dbPath);
    const auto run = [] {
        while (end_editor_pending_work() > 0) {
            end_editor_update();
        }
    };
    const auto send = [&](const std::string& command) {
        const std::string result = end_editor_send(command.c_str());
        INFO(command);
        REQUIRE(result.empty());
        run();
        INFO(reader.get<MapEditorRow>(1).note);
        REQUIRE(reader.get<MapEditorRow>(1).noteKind != "error");
        return reader.get<MapEditorRow>(1).note;
    };
    send("game.open\t" + argument(folder));
    send("map.open\tmaps/sides/sides.map");
    REQUIRE(reader.get<MapRow>(1).state == "ready");
    const auto scriptRows = [&] {
        return reader.count<MapScriptRow>();
    };
    const auto before = scriptRows();

    // map.ini as a whole, then its object placed at once; one undo step.
    CHECK(send("map.ini.set\t" + argument("Object EndThing\n  Side = America\n  KindOf = VEHICLE\nEnd\n")) ==
          "map.ini: 4 lines, 1 objects");
    const auto objects = reader.get<MapRow>(1).objectCount;
    send("map.place\tEndThing\t10\t10\t0\tteamPlyrRed");
    CHECK(reader.get<MapRow>(1).objectCount == objects + 1);
    send("map.undo");
    send("map.undo");
    CHECK(end_editor_send("map.place\tEndThing\t10\t10\t0\tteamPlyrRed") == std::string("error:unknown_template"));
    run();
    send("note.clear");  // the refusal's note

    // The import: its scripts in the store, its team an owner map.place takes.
    CHECK(send("scripts.import\t" + argument(folder / "ships.scb")) ==
          "Imported 2 scripts and 1 script group for 1 player, 1 team (1 team skipped: the map has them already)");
    CHECK(scriptRows() == before + 4);  // two scripts, the group and its script
    using namespace sqlite_orm;
    CHECK(reader.count<MapScriptRow>(where(c(&MapScriptRow::name) == "[END additions] ships")) == 1);
    CHECK(reader.count<MapScriptPlayerRow>() == 2);
    send("map.place\tTestTank\t10\t10\t0\tteamNew");
    send("map.undo");
    send("map.undo");
    CHECK(scriptRows() == before);

    const std::string missing = end_editor_send("scripts.import");
    CHECK(missing == "error:missing_argument");
    end_editor_shutdown();
}
