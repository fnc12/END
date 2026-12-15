// The map's scripts: the templates against the engine's source, the PlayerScriptsList reader on
// made-up chunks (every kind of entry, old versions, unknown types, damaged chunks), the file kept
// byte for byte, and what the store and the agent server show. No game data is needed.
#include "end_editor/editor_core_c.h"
#include "map_document.h"
#include "map_file.h"
#include "map_scripts.h"
#include "script_template_source.h"
#include "script_templates.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <set>
#include <fstream>
#include <iterator>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    std::string readText(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        // The generated tables are LF; a checkout with core.autocrlf (Windows runner) may have CRLF.
        text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
        return text;
    }

    std::int32_t conditionType(std::string_view name) {
        const auto type = findScriptTemplate(ScriptLineKind::condition, name);
        REQUIRE(type);
        return *type;
    }
    std::int32_t actionType(std::string_view name) {
        const auto type = findScriptTemplate(ScriptLineKind::action, name);
        REQUIRE(type);
        return *type;
    }

    // Parameter::WriteParameter.
    struct Param {
        ScriptParameterType type;
        std::int32_t integer = 0;
        float real = 0;
        std::string text;
        std::array<float, 3> xyz{};
    };
    Param text(ScriptParameterType type, std::string value) {
        return Param{type, 0, 0, std::move(value)};
    }
    Param number(ScriptParameterType type, std::int32_t value) {
        return Param{type, value};
    }

    void writeParam(ChunkWriter& w, const Param& p) {
        w.body.u32(std::uint32_t(p.type));
        if (p.type == ScriptParameterType::COORD3D) {
            w.body.floats({p.xyz[0], p.xyz[1], p.xyz[2]});
        } else {
            w.body.u32(std::uint32_t(p.integer)).f32(p.real);
            w.ascii(p.text);
        }
    }

    // A Condition, ScriptAction or ScriptActionFalse chunk; `name` "" writes no name key (old versions).
    void writeLine(ChunkWriter& w,
                   const char* chunk,
                   std::uint16_t version,
                   std::int32_t type,
                   const std::string& name,
                   const std::vector<Param>& params) {
        w.open(chunk, version);
        w.body.u32(std::uint32_t(type));
        if (!name.empty()) {
            w.body.u32((w.id(name) << 8) | 3);  // DataChunkOutput::writeNameKey: a name id and ASCII
        }
        w.body.u32(std::uint32_t(params.size()));
        for (const auto& p: params) {
            writeParam(w, p);
        }
        w.close();
    }

    struct Flags {
        bool active = true, oneShot = false, easy = true, normal = true, hard = true, subroutine = false;
        std::int32_t delay = 0;
    };
    template<class Body>
    void writeScript(ChunkWriter& w, std::uint16_t version, const std::string& name, const Flags& f, Body&& body) {
        w.open("Script", version);
        w.ascii(name).ascii("comment of " + name).ascii("").ascii("");
        w.body.u8(f.active).u8(f.oneShot).u8(f.easy).u8(f.normal).u8(f.hard).u8(f.subroutine);
        if (version >= 2) {
            w.body.u32(std::uint32_t(f.delay));
        }
        body();
        w.close();
    }

    void player(ChunkWriter& w, const std::string& name, const std::string& faction, bool human = false) {
        w.dict({{"playerName", 3, 0, 0, name},
                {"playerFaction", 3, 0, 0, faction},
                {"playerDisplayName", 4, 0, 0, name.empty() ? "Neutral" : name},
                {"playerIsHuman", 0, human}});
        w.body.u32(0);  // build list
    }

    using P = ScriptParameterType;

    // Four players (neutral, PlyrCivilian, two of side America) and their scripts: everything
    // the reader has to know.
    void sidesWithScripts(ChunkWriter& w) {
        w.body.u32(4);
        player(w, "", "");
        player(w, "PlyrCivilian", "FactionCivilian");
        player(w, "SkirmishAmerica", "FactionAmerica");
        player(w, "SkirmishAmerica2", "FactionAmerica");
        w.body.u32(2);
        w.dict({{"teamName", 3, 0, 0, "teamPlyrCivilian"}, {"teamOwner", 3, 0, 0, "PlyrCivilian"}});
        w.dict({{"teamName", 3, 0, 0, "teamSkirmishAmerica"}, {"teamOwner", 3, 0, 0, "SkirmishAmerica"}});
        w.open("PlayerScriptsList", 1);
        w.open("ScriptList", 1).close();  // the neutral player: none
        w.open("ScriptList", 1);
        Flags rules;
        rules.oneShot = true;
        rules.delay = 5;
        writeScript(w, 2, "Rules", rules, [&] {
            w.open("OrCondition", 1);
            writeLine(w, "Condition", 4, conditionType("TEAM_DESTROYED"), "TEAM_DESTROYED", {text(P::TEAM, "teamA")});
            w.close();
            w.open("OrCondition", 1);
            writeLine(w,
                      "Condition",
                      4,
                      conditionType("COUNTER"),
                      "COUNTER",
                      {text(P::COUNTER, "kills"), number(P::COMPARISON, 3), number(P::INT, 5)});
            writeLine(w, "Condition", 1, conditionType("CONDITION_TRUE"), "", {});  // version 1: no name
            w.close();
            writeLine(w,
                      "ScriptAction",
                      2,
                      actionType("SET_FLAG"),
                      "SET_FLAG",
                      {text(P::FLAG, "done"), number(P::BOOLEAN, 1)});
            // Stored as type 0 with VICTORY's name: the engine takes the name's template.
            writeLine(w, "ScriptAction", 2, 0, "VICTORY", {});
            Param at{P::COORD3D};
            at.xyz = {100.5f, 200, 0};
            Param angle{P::ANGLE};
            angle.real = 3.14159265f / 2;
            writeLine(w,
                      "ScriptAction",
                      2,
                      actionType("CREATE_OBJECT"),
                      "CREATE_OBJECT",
                      {text(P::OBJECT_TYPE, "AmericaTankCrusader"), text(P::TEAM, "<This Team>"), at, angle});
            writeLine(w, "ScriptActionFalse", 2, 9999, "NOT_AN_ACTION", {number(P::INT, 7), text(P::UNIT, "Bob")});
            // One parameter too few for MOVE_TEAM_TO.
            writeLine(w, "ScriptActionFalse", 2, actionType("MOVE_TEAM_TO"), "MOVE_TEAM_TO", {text(P::TEAM, "teamA")});
            w.open("Mystery", 1);
            w.body.u32(1);
            w.close();
        });
        w.open("ScriptGroup", 2);
        w.ascii("Waves");
        w.body.u8(0).u8(1);  // inactive, subroutine
        writeScript(w, 1, "Wave 1", Flags{}, [&] {  // version 1: no delay
            w.open("OrCondition", 1);
            writeLine(w, "Condition", 4, conditionType("CONDITION_TRUE"), "CONDITION_TRUE", {});
            w.close();
            writeLine(w,
                      "ScriptAction",
                      2,
                      actionType("MOVE_TEAM_TO"),
                      "MOVE_TEAM_TO",
                      {text(P::TEAM, "teamA"), text(P::WAYPOINT, "Path 1")});
            // A damaged action: it says two parameters and has one.
            w.open("ScriptAction", 2);
            w.body.u32(std::uint32_t(actionType("SET_FLAG"))).u32((w.id("SET_FLAG") << 8) | 3).u32(2);
            writeParam(w, text(P::FLAG, "half"));
            w.close();
        });
        w.close();
        w.close();
        w.open("ScriptList", 1);
        Flags easy;
        easy.normal = false;
        easy.hard = false;
        writeScript(w, 2, "AI", easy, [&] {
            w.open("OrCondition", 1);
            writeLine(w,
                      "Condition",
                      4,
                      conditionType("PLAYER_ALL_DESTROYED"),
                      "PLAYER_ALL_DESTROYED",
                      {text(P::SIDE, "<This Player>")});
            w.close();
        });
        w.close();
        w.open("ScriptList", 1).close();
        w.close();
    }

    std::string scriptMap() {
        return testMap(2, sidesWithScripts);
    }

    // The same players, no script at all (like the game's multiplayer maps, e.g. Bitter Winter).
    void sidesWithoutScripts(ChunkWriter& w) {
        w.body.u32(4);
        player(w, "", "");
        player(w, "PlyrCivilian", "FactionCivilian");
        player(w, "SkirmishAmerica", "FactionAmerica");
        player(w, "SkirmishAmerica2", "FactionAmerica");
        w.body.u32(0);
        w.open("PlayerScriptsList", 1);
        for (int i = 0; i < 4; ++i) {
            w.open("ScriptList", 1).close();
        }
        w.close();
    }
}

TEST_CASE("Script templates: the core's tables are what the engine's source says") {
    const std::filesystem::path repository = END_EDITOR_REPOSITORY_DIR;
    if (!std::filesystem::exists(repository / end_editor_tools::scriptEnginePath)) {
        SKIP("the engine's source is not in this checkout (" << repository.string() << ")");
    }
    end_editor_tools::SourceTemplates templates;
    std::string error;
    REQUIRE(end_editor_tools::readScriptTemplateSources(repository, templates, error));
    INFO("run end-editor-cli --script-templates <repository> to write them again");
    CHECK(end_editor_tools::renderParameterTypes(templates) ==
          readText(std::filesystem::path(END_EDITOR_CORE_SOURCE_DIR) / "script_parameter_types.inc"));
    CHECK(end_editor_tools::renderTemplates(templates) ==
          readText(std::filesystem::path(END_EDITOR_CORE_SOURCE_DIR) / "script_templates.inc"));
    // And the compiled tables are the same as what was read.
    REQUIRE(scriptTemplates(ScriptLineKind::condition).size() == templates.conditions.size());
    REQUIRE(scriptTemplates(ScriptLineKind::action).size() == templates.actions.size());
    REQUIRE(scriptParameterTypeCount() == templates.parameterTypes.size());
    for (std::size_t i = 0; i < templates.actions.size(); ++i) {
        const auto& compiled = scriptTemplates(ScriptLineKind::action)[i];
        CHECK(compiled.internalName == templates.actions[i].internalName);
        CHECK(compiled.parameterCount == templates.actions[i].numParameters);
    }
    // The END actions come last, after the original ones.
    CHECK(templates.actionTypes.back() == "TEAM_SET_MODEL_CONDITION");
}

TEST_CASE("Script templates: names, parameter types and sentences") {
    const auto& destroyed = scriptTemplates(ScriptLineKind::condition)[std::size_t(conditionType("TEAM_DESTROYED"))];
    CHECK(destroyed.parameterCount == 1);
    CHECK(destroyed.parameters[0] == ScriptParameterType::TEAM);
    CHECK(scriptParameterTypeName(std::int32_t(ScriptParameterType::WAYPOINT)) == "WAYPOINT");
    CHECK(scriptParameterTypeName(9999).empty());
    CHECK_FALSE(findScriptTemplate(ScriptLineKind::action, "NOT_AN_ACTION"));
}

TEST_CASE("Scripts: the PlayerScriptsList is read as the engine reads it") {
    MapFile map;
    std::string error;
    REQUIRE(parseMap(scriptMap(), map, error));
    CHECK(map.warnings.empty());
    REQUIRE(map.scripts.present);
    CHECK(map.scripts.problems.empty());
    REQUIRE(map.scripts.lists.size() == 4);
    CHECK(map.scripts.lists[0].entries.empty());

    const auto& civilian = map.scripts.lists[1].entries;
    REQUIRE(civilian.size() == 2);
    const auto& rules = std::get<Script>(civilian[0]);
    CHECK(rules.name == "Rules");
    CHECK(rules.comment == "comment of Rules");
    CHECK(rules.oneShot);
    CHECK(rules.delaySeconds == 5);
    REQUIRE(rules.conditions.size() == 2);
    REQUIRE(rules.conditions[0].conditions.size() == 1);
    CHECK(scriptLineText(rules.conditions[0].conditions[0], ScriptLineKind::condition) ==
          " Team 'teamA' has been destroyed.");
    REQUIRE(rules.conditions[1].conditions.size() == 2);
    CHECK(scriptLineText(rules.conditions[1].conditions[0], ScriptLineKind::condition) ==
          "Counter 'kills' IS Greater Than or Equal To  5 ");
    const auto& old = rules.conditions[1].conditions[1];
    CHECK_FALSE(old.hasStoredName);
    CHECK(old.status == ScriptLineStatus::known);
    CHECK(scriptLineText(old, ScriptLineKind::condition) == "True.");

    REQUIRE(rules.actions.size() == 3);
    CHECK(scriptLineText(rules.actions[0], ScriptLineKind::action) == "Set Flag named 'done' to TRUE");
    CHECK(rules.actions[1].status == ScriptLineStatus::matchedByName);
    CHECK(rules.actions[1].templateIndex == actionType("VICTORY"));
    CHECK(scriptLineText(rules.actions[2], ScriptLineKind::action) ==
          "Spawn object 'AmericaTankCrusader' in Team '<This Team>' at position ((100.50,200.00,0.00)), rotated 90.00 "
          "degrees .");
    REQUIRE(rules.falseActions.size() == 2);
    CHECK(rules.falseActions[0].status == ScriptLineStatus::unknown);
    CHECK(scriptLineText(rules.falseActions[0], ScriptLineKind::action) ==
          "Unknown action 9999 \"NOT_AN_ACTION\":  7 , Unit 'Bob'");
    CHECK(rules.falseActions[1].status == ScriptLineStatus::parameterCount);
    CHECK(scriptLineText(rules.falseActions[1], ScriptLineKind::action) == "Move Team 'teamA' to .");
    REQUIRE(rules.unknown.size() == 1);
    CHECK(rules.unknown[0].name == "Mystery");

    const auto& waves = std::get<ScriptGroup>(civilian[1]);
    CHECK(waves.name == "Waves");
    CHECK_FALSE(waves.active);
    CHECK(waves.subroutine);
    REQUIRE(waves.scripts.size() == 1);
    const auto& wave = waves.scripts[0];
    CHECK(wave.version == 1);
    CHECK(wave.delaySeconds == 0);
    REQUIRE(wave.actions.size() == 2);
    CHECK(scriptLineText(wave.actions[0], ScriptLineKind::action) == "Move Team 'teamA' to Waypoint 'Path 1'.");
    // The damaged action: what could be read, and why the rest could not.
    CHECK_FALSE(wave.actions[1].problem.empty());
    CHECK(wave.actions[1].parameters.size() == 1);
    CHECK(wave.problem.empty());

    const auto& ai = std::get<Script>(map.scripts.lists[2].entries.at(0));
    CHECK(ai.easy);
    CHECK_FALSE(ai.normal);
    CHECK(scriptLineText(ai.conditions.at(0).conditions.at(0), ScriptLineKind::condition) ==
          "Everything belonging to Player '<This Player>' has been destroyed.");
}

TEST_CASE("Scripts: a PlayerScriptsList that cannot be read is a problem of the scripts, and kept") {
    const auto bytes = testMap();  // its PlayerScriptsList holds 4 bytes that are no chunk
    MapFile map;
    std::string error;
    REQUIRE(parseMap(bytes, map, error));
    CHECK(map.warnings.empty());
    CHECK(map.scripts.present);
    CHECK(map.scripts.lists.empty());
    REQUIRE(map.scripts.problems.size() == 1);
    MapDocument document(std::move(map));
    CHECK(document.save() == bytes);
}

TEST_CASE("Scripts: a map with scripts is saved byte for byte") {
    const auto bytes = scriptMap();
    MapFile map;
    std::string error;
    REQUIRE(parseMap(bytes, map, error));
    MapDocument document(std::move(map));
    CHECK(document.save() == bytes);
}

TEST_CASE("Parameter text: WorldBuilder's words for each kind of value") {
    const auto show = [](ScriptParameterType type, std::int32_t integer, float real = 0, std::string text = "") {
        ScriptParameter p;
        p.type = std::int32_t(type);
        p.value = ScriptParameter::Plain{integer, real, std::move(text)};
        return scriptParameterText(p);
    };
    CHECK(show(P::AI_MOOD, -2) == "Sleep");
    CHECK(show(P::RELATION, 2) == "Friend");
    CHECK(show(P::BOOLEAN, 0) == "FALSE");
    CHECK(show(P::PERCENT, 0, 0.5f) == "50.00%");
    CHECK(show(P::COLOR, 0x00FF8000) == " R:255 G:128 B:0 ");
    CHECK(show(P::BOUNDARY, 9) == "Boundary Green");
    CHECK(show(P::SURFACES_ALLOWED, 3) == "Surfaces Allowed: Ground or Air");
    CHECK(show(P::WAYPOINT, 0, 0, "") == "Waypoint '?\?\?'");
    CHECK(show(P::KIND_OF_PARAM, 4, 0, "INFANTRY") == "Kind is 'INFANTRY'");
    CHECK(show(P::TEXT_STRING, 0, 0, "Gr\xFC\xDF") == "String: 'Gr\xC3\xBC\xC3\x9F'");  // Latin-1 bytes as UTF-8
    ScriptParameter unknown;
    unknown.type = 77;
    unknown.value = ScriptParameter::Plain{3, 1.5f, "x"};
    CHECK(scriptParameterText(unknown) == "[parameter type 77: 3, 1.50, 'x']");
}

TEST_CASE("Scripts in the store: players, the tree, sentences with their values, hints") {
    const TemporaryFolder temporaryFolder("scripts-store");
    const auto& folder = temporaryFolder.path();
    writeBig(folder / "MapsZH.big", {{"Maps\\Script Map\\Script Map.map", refPack(scriptMap())}});
    writeBig(folder / "INIZH.big",
             {{"Data\\INI\\Object\\Rocks.ini", "Object TestTree\nEnd\n"},
              {"Data\\INI\\PlayerTemplate.ini",
               "PlayerTemplate FactionCivilian\n  Side = Civilian\n  PlayableSide = No\nEnd\n"
               "PlayerTemplate FactionAmerica\n  Side = America\n  PlayableSide = Yes\nEnd\n"}});
    // WorldBuilder's names for the list (a loose file, like the game's).
    std::filesystem::create_directories(folder / "Data" / "Scripts");
    std::ofstream(folder / "Data" / "Scripts" / "Scripts.ini")
        << "ScriptAction\r\n  InternalName = \"SET_FLAG\";\r\n  UIName = \"Scripting/Flags/Set flag to value\";\r\n"
           "  HelpText=\"No Help.\"\r\nEnd\r\n";
    const auto dbPath = (folder / "store.sqlite").string();
    REQUIRE(end_editor_initialize(dbPath.c_str()));
    auto reader = makeStorage(dbPath);
    const auto run = [] {
        while (end_editor_pending_work() > 0) {
            end_editor_update();
        }
    };
    REQUIRE(std::string(end_editor_send(("game.open\t" + argument(folder)).c_str())).empty());
    run();
    REQUIRE(std::string(end_editor_send("map.open\tmaps/script map/script map.map")).empty());
    run();
    REQUIRE(reader.get<MapRow>(1).state == "ready");
    using namespace sqlite_orm;

    const auto players = reader.get_all<MapScriptPlayerRow>(order_by(&MapScriptPlayerRow::id));
    REQUIRE(players.size() == 4);
    CHECK(players[0].label == "(neutral)");
    CHECK(players[0].role == "neutral");
    CHECK(players[1].role == "civilian");
    CHECK(players[1].scriptCount == 2);
    CHECK(players[1].groupCount == 1);
    CHECK(players[1].problemCount == 4);  // the unknown action, the parameter count, Mystery, the damaged action
    CHECK(players[2].role == "skirmish");
    CHECK(players[2].factionSide == "America");
    CHECK(players[1].hint.find("Map rules: ") == 0);
    CHECK(players[1].hint.find("The first human player also runs a copy of them.") != std::string::npos);
    CHECK(players[2].hint == "AI template: not a real player in skirmish and online games. Its scripts are copied to "
                             "every AI player of the America side.");
    CHECK(players[2].hintSource.find("Player::initFromDict") != std::string::npos);
    CHECK(players[3].role == "unused");
    CHECK(players[3].hint ==
          "Not used in skirmish and online games: the America AI players copy the scripts of SkirmishAmerica, not "
          "these.");
    // The text is plain words; the engine's names are kept apart, for a tooltip.
    for (const auto& player: players) {
        CHECK(player.hint.find("::") == std::string::npos);
        CHECK(player.hint.find('\\') == std::string::npos);
    }

    // The tree: groups first, then scripts, as WorldBuilder shows them.
    const auto top = reader.get_all<MapScriptRow>(
        where(c(&MapScriptRow::playerId) == players[1].id && c(&MapScriptRow::groupId) == 0),
        order_by(&MapScriptRow::position));
    REQUIRE(top.size() == 2);
    CHECK(top[0].kind == "group");
    CHECK(top[0].label == "[S na]Waves");
    CHECK(top[0].scriptCount == 1);
    CHECK(top[1].label == "[ns A D] [E N H]Rules");
    CHECK(top[1].delaySeconds == 5);
    CHECK(top[1].orCount == 2);
    CHECK(top[1].conditionCount == 3);
    CHECK(top[1].actionCount == 3);
    CHECK(top[1].falseActionCount == 2);
    CHECK(top[1].problem.find("Mystery") != std::string::npos);
    CHECK(top[1].searchText.find("counter 'kills'") != std::string::npos);
    const auto inGroup = reader.get_all<MapScriptRow>(where(c(&MapScriptRow::groupId) == top[0].id));
    REQUIRE(inGroup.size() == 1);
    CHECK(inGroup[0].name == "Wave 1");

    const auto lines = reader.get_all<MapScriptLineRow>(where(c(&MapScriptLineRow::scriptId) == top[1].id),
                                                        order_by(&MapScriptLineRow::id));
    REQUIRE(lines.size() == 8);
    CHECK(lines[0].section == "if");
    CHECK(lines[1].clause == 1);
    CHECK(lines[3].section == "then");
    CHECK(lines[3].templateName == "Scripting/Flags/Set flag to value");  // Scripts.ini's name
    CHECK(lines[4].status == "matched_by_name");
    CHECK(lines[4].templateName == "Multiplayer_/ Announce victory.");  // the code's name
    CHECK(lines[6].section == "else");
    CHECK(lines[6].status == "unknown");
    CHECK(lines[6].note.find("Null operation") != std::string::npos);
    CHECK(lines[7].status == "parameter_count");
    const auto parts = reader.get_all<MapScriptPartRow>(where(c(&MapScriptPartRow::lineId) == lines[3].id),
                                                        order_by(&MapScriptPartRow::position));
    REQUIRE(parts.size() == 4);
    CHECK(parts[0].text == "Set ");
    CHECK_FALSE(parts[0].value);
    CHECK(parts[1].text == "Flag named 'done'");
    CHECK(parts[1].value);
    CHECK(parts[1].parameterType == "FLAG");
    CHECK(parts[1].raw == "done");

    // Hints: the map's (multiplayer, order), the script's flags and special names.
    const auto mapHints = reader.get_all<MapScriptHintRow>(
        where(c(&MapScriptHintRow::scriptId) == 0 && c(&MapScriptHintRow::playerId) == 0));
    CHECK(std::any_of(mapHints.begin(), mapHints.end(), [](const auto& h) {
        return h.topic == "multiplayer" && h.text.find("2 start positions") != std::string::npos &&
               h.source.find("prepareForMP_or_Skirmish") != std::string::npos;
    }));
    CHECK(std::none_of(mapHints.begin(), mapHints.end(), [](const auto& h) {
        return h.topic == "empty";
    }));
    for (const auto& h: reader.iterate<MapScriptHintRow>()) {
        INFO(h.text);
        CHECK(h.text.find("::") == std::string::npos);
        CHECK(h.text.find(".scb") == std::string::npos);
    }
    const auto topics = [&](std::int64_t scriptId) {
        std::set<std::string> result;
        for (const auto& h: reader.iterate<MapScriptHintRow>(where(c(&MapScriptHintRow::scriptId) == scriptId))) {
            result.insert(h.topic);
        }
        return result;
    };
    CHECK(topics(top[1].id) == std::set<std::string>{"delay", "one_shot", "special"});
    CHECK(topics(top[0].id) == std::set<std::string>{"inactive", "subroutine"});
    const auto ai = reader.get_all<MapScriptRow>(where(c(&MapScriptRow::playerId) == players[2].id));
    REQUIRE(ai.size() == 1);
    CHECK(topics(ai[0].id) == std::set<std::string>{"difficulty", "special"});
    end_editor_shutdown();
}

TEST_CASE("Scripts in the store: a map without scripts says so in plain words") {
    const TemporaryFolder temporaryFolder("scripts-empty");
    const auto& folder = temporaryFolder.path();
    writeBig(folder / "MapsZH.big", {{"Maps\\Empty Map\\Empty Map.map", refPack(testMap(2, sidesWithoutScripts))}});
    writeBig(folder / "INIZH.big",
             {{"Data\\INI\\Object\\Rocks.ini", "Object TestTree\nEnd\n"},
              {"Data\\INI\\PlayerTemplate.ini",
               "PlayerTemplate FactionCivilian\n  Side = Civilian\n  PlayableSide = No\nEnd\n"
               "PlayerTemplate FactionAmerica\n  Side = America\n  PlayableSide = Yes\nEnd\n"}});
    const auto dbPath = (folder / "store.sqlite").string();
    REQUIRE(end_editor_initialize(dbPath.c_str()));
    auto reader = makeStorage(dbPath);
    const auto run = [] {
        while (end_editor_pending_work() > 0) {
            end_editor_update();
        }
    };
    REQUIRE(std::string(end_editor_send(("game.open\t" + argument(folder)).c_str())).empty());
    run();
    REQUIRE(std::string(end_editor_send("map.open\tmaps/empty map/empty map.map")).empty());
    run();
    REQUIRE(reader.get<MapRow>(1).state == "ready");
    using namespace sqlite_orm;

    CHECK(reader.count<MapScriptRow>() == 0);
    const auto mapHints = reader.get_all<MapScriptHintRow>(
        where(c(&MapScriptHintRow::scriptId) == 0 && c(&MapScriptHintRow::playerId) == 0),
        order_by(&MapScriptHintRow::id));
    REQUIRE(mapHints.size() == 2);  // nothing about the order scripts run in, or the players' places
    CHECK(mapHints[0].topic == "empty");
    CHECK(mapHints[0].text == "This map has no scripts.");
    CHECK(mapHints[1].topic == "empty_play");
    CHECK(mapHints[1].text == "In skirmish and online games the AI players use the game's standard AI scripts.");
    CHECK(mapHints[1].source.find("SkirmishScripts.scb") != std::string::npos);

    const auto players = reader.get_all<MapScriptPlayerRow>(order_by(&MapScriptPlayerRow::id));
    REQUIRE(players.size() == 4);
    CHECK(players[0].hint == "The neutral player owns the objects that belong to no player.");
    CHECK(players[1].hint == "Map rules: in skirmish and online games the Civilian player stays for the whole match. "
                             "It has no scripts, so this map adds no rules of its own.");
    CHECK(players[2].hint == "AI template: not a real player in skirmish and online games. It has no scripts, so the "
                             "America AI players use the game's standard AI scripts.");
    for (const auto& player: players) {
        CHECK(player.scriptCount == 0);
        CHECK(player.groupCount == 0);
    }
    end_editor_shutdown();
}
