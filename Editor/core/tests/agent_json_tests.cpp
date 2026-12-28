// The agent server's JSON (agent/json/): each model's shape exactly as an agent reads it (field
// names, their order, what is left out), and back again: a model turned into JSON text and parsed
// is the same model.
#include "agent/json/answer_json.h"
#include "agent/json/catalog_json.h"
#include "agent/json/json_text.h"
#include "agent/json/layer_json.h"
#include "agent/json/map_object_json.h"
#include "agent/json/map_slot_rules_json.h"
#include "agent/json/player_json.h"
#include "agent/json/polygon_trigger_json.h"
#include "agent/json/script_json.h"
#include "agent/json/state_json.h"
#include "agent/json/trigger_function_json.h"
#include "agent/json/trigger_json.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <limits>
#include <string>
#include <string_view>

using namespace end_editor::agent;

namespace {
    // The model's JSON text, and the model read back from that text.
    template<class Model>
    std::string shapeOf(const Model& model) {
        const auto text = jsonText(Json(model));
        CHECK(Json::parse(text).get<Model>() == model);
        return text;
    }

    MapState mapState() {
        MapState mapState;
        mapState.path = "maps/test map/test map.map";
        mapState.name = "Test Map";
        mapState.state = "ready";
        mapState.progress = 0.5;
        mapState.width = 64;
        mapState.height = 32;
        mapState.objectCount = 3;
        mapState.objectRevision = 7;
        mapState.edited = true;
        mapState.lastObject = 2;
        return mapState;
    }

    MapEditorState mapEditorState() {
        MapEditorState mapEditorState;
        mapEditorState.tool = "object";
        mapEditorState.templateName = "TestTree";
        mapEditorState.angle = 90;
        mapEditorState.note = "No such object";
        mapEditorState.noteKind = "error";
        mapEditorState.noteSerial = 4;
        mapEditorState.selectionCount = 1;
        mapEditorState.waterMode = "area";
        mapEditorState.waterHeight = 7;
        mapEditorState.passabilityMode = "impassable";
        mapEditorState.passabilityVisible = true;
        mapEditorState.sideShown = "America";
        mapEditorState.brushShape = "round";
        mapEditorState.brushWidth = 30;
        mapEditorState.brushFeather = 30;
        mapEditorState.heightStrength = 1.875;
        mapEditorState.heightTarget = 10;
        mapEditorState.smoothRate = 2;
        mapEditorState.smoothRadius = 1;
        mapEditorState.rampWidth = 40;
        return mapEditorState;
    }
}

TEST_CASE("Agent JSON: text is compact UTF-8 and always valid") {
    auto json = Json::object();
    json["text"] = "a\"b\\c\n\t\x01";
    json["utf8"] = "\xD0\x94\xE2\x82\xAC";
    json["broken"] = "x\xFFy\xC3";
    json["int"] = -7;
    json["real"] = 0.25;
    json["whole"] = 7.0;
    json["nan"] = std::numeric_limits<double>::quiet_NaN();
    json["list"] = Json::array({1, "two", Json::object(), nullptr});
    // Bytes that are not UTF-8 become U+FFFD (as UTF-8), a number that is not finite null.
    CHECK(jsonText(json) == "{\"text\":\"a\\\"b\\\\c\\n\\t\\u0001\",\"utf8\":\"\xD0\x94\xE2\x82\xAC\","
                            "\"broken\":\"x\xEF\xBF\xBDy\xEF\xBF\xBD\",\"int\":-7,\"real\":0.25,\"whole\":7.0,"
                            "\"nan\":null,\"list\":[1,\"two\",{},null]}");
}

TEST_CASE("Agent JSON: the state an answer carries") {
    CHECK(shapeOf(StatusState{"ready", "Ready", "/game", 12, 3}) ==
          R"({"state":"ready","message":"Ready","game_dir":"/game","object_count":12,"revision":3})");
    CHECK(shapeOf(mapState()) ==
          R"({"path":"maps/test map/test map.map","name":"Test Map","state":"ready","message":"","progress":0.5,)"
          R"("width":64,"height":32,"object_count":3,"model_count":0,"models_loaded":0,"object_revision":7,)"
          R"("undo_count":0,"redo_count":0,"edited":true,"last_object":2,"edit_message":"","saved_path":"",)"
          R"("save_conflict":"","polygon_revision":0,"polygon_count":0,"last_polygon":0})");
    CHECK(
        shapeOf(mapEditorState()) ==
        R"({"tool":"object","template":"TestTree","road_type":"","team":"","angle":90.0,"picker":false,)"
        R"("pending":false,"note":"No such object","note_kind":"error","note_serial":4,"selection_count":1,)"
        R"("clipboard_count":0,"polygons_shown":false,"polygons_visible":false,"polygon":null,"polygon_point":-1,"draft_count":0,)"
        R"("water_areas_visible":false,"water_mode":"area","water_height":7,"brush_shape":"round","brush_width":30.0,)"
        R"("brush_feather":30.0,"height_strength":1.875,"height_target":10.0,"smooth_rate":2,)"
        R"("smooth_radius":1,"ramp_width":40.0,"texture":"","passability_mode":"impassable",)"
        R"("passability_shown":false,"passability_visible":true,"side_shown":"America"})");
    CHECK(shapeOf(ModelState{"TTree", "ready", "", "TTree.Idle"}) ==
          R"({"name":"TTree","state":"ready","message":"","animation":"TTree.Idle"})");
    CHECK(shapeOf(PlayState{"exited", "", "/maps/__EditorTest.map", 1, 2}) ==
          R"({"state":"exited","message":"","map_path":"/maps/__EditorTest.map","exit_code":1,"runs":2})");

    // Each part only when the store has its row.
    EditorState editorState;
    editorState.pendingJobs = 2;
    CHECK(shapeOf(editorState) == R"({"pending_jobs":2})");
    editorState.statusState = StatusState{"idle", "", "", 0, 0};
    editorState.mapEditorState = mapEditorState();
    CHECK(shapeOf(editorState).rfind(R"({"status":{"state":"idle",)", 0) == 0);
    CHECK(Json(editorState).contains("editor"));
    CHECK_FALSE(Json(editorState).contains("map"));
    editorState.mapState = mapState();
    editorState.modelState = ModelState{};
    editorState.playState = PlayState{};
    const Json editorStateJson = editorState;
    std::string order;
    for (const auto& item: editorStateJson.items()) {
        order += item.key() + " ";
    }
    CHECK(order == "status map editor model play pending_jobs ");
    shapeOf(editorState);
}

TEST_CASE("Agent JSON: map objects, players, the catalog") {
    const MapObject mapObject{5, "TestTree", "model", 12.5, 7, 0, 0, 1.5, "teamPlayer", 0, 0, "China", true};
    CHECK(shapeOf(mapObject) ==
          R"({"id":5,"template":"TestTree","kind":"model","x":12.5,"y":7.0,"z":0.0,"height":0.0,"angle":1.5,)"
          R"("owner":"teamPlayer","flags":0,"start":0,"side":"China","hidden":true})");
    const MapObjectDetail mapObjectDetail{mapObject, {MapObjectProperty{"objectEnabled", "bool", "true"}}};
    CHECK(shapeOf(mapObjectDetail) ==
          R"({"id":5,"template":"TestTree","kind":"model","x":12.5,"y":7.0,"z":0.0,"height":0.0,"angle":1.5,)"
          R"("owner":"teamPlayer","flags":0,"start":0,"side":"China","hidden":true,)"
          R"("properties":[{"key":"objectEnabled","type":"bool","value":"true"}]})");
    CHECK(shapeOf(Player{"Player_1", "Player 1", "teamPlayer_1", false, 1}) ==
          R"({"name":"Player_1","display_name":"Player 1","team":"teamPlayer_1","neutral":false,"start":1})");
    CHECK(shapeOf(MapEntry{"maps/a/a.map", "A", "MapsZH.big"}) ==
          R"({"path":"maps/a/a.map","name":"A","source":"MapsZH.big"})");
    CHECK(shapeOf(TemplateEntry{"TestTree", "Civilian", "STRUCTURE", "SHRUBBERY", "No", "TTree"}) ==
          R"({"name":"TestTree","side":"Civilian","kind_of":"STRUCTURE","editor_sorting":"SHRUBBERY",)"
          R"("buildable":"No","model":"TTree"})");
}

TEST_CASE("Agent JSON: polygon triggers and the editor's polygon trigger state") {
    const PolygonTrigger
        polygonTrigger{12, "Strait", "area", false, false, 0, "", true, true, {{0, 0, 5}, {100, 0, 5}, {100, 50, 6}}};
    CHECK(shapeOf(polygonTrigger) ==
          R"({"id":12,"name":"Strait","kind":"area","water":false,"river":false,"river_start":0,"layer":"",)"
          R"("added":true,"changed":true,"point_count":3,"points":[[0,0,5],[100,0,5],[100,50,6]]})");
    auto withPolygon = mapEditorState();
    withPolygon.polygonsShown = true;
    withPolygon.polygonsVisible = true;
    withPolygon.polygon = 12;
    withPolygon.polygonPoint = 2;
    CHECK(
        shapeOf(withPolygon)
            .find(R"("polygons_shown":true,"polygons_visible":true,"polygon":12,"polygon_point":2,"draft_count":0,)") !=
        std::string::npos);
    WaitAnswer waitAnswer;
    waitAnswer.done = true;
    waitAnswer.polygonTrigger = 12;
    CHECK(shapeOf(waitAnswer) == R"({"ok":true,"done":true,"polygon_trigger":12,"state":{"pending_jobs":0}})");
}

TEST_CASE("Agent JSON: the map's layer") {
    // No layer row: only the lists.
    CHECK(shapeOf(Layer{}) == R"({"objects":[],"notes":[]})");

    LayerObject layerObject;
    layerObject.name = "MyTank";
    layerObject.layer = "map";
    layerObject.parent = "AmericaTankCrusader";
    layerObject.commandSet = "MyTankSet";
    layerObject.buildCost = 900;
    layerObject.buildTime = 10;
    layerObject.tint = {1, 0.5, 0.25};
    layerObject.layerWeapons = {LayerWeapon{"PRIMARY", "MyGun", true, 40.0},
                                LayerWeapon{"SECONDARY", "Gun", false, {}}};
    layerObject.commandSetButtons = {CommandSetButton{1, "Command_Stop"}};
    Layer layer;
    layer.layerSummary = LayerSummary{1, 0, 1, true, "Copied", "Object MyTank\nEnd\n", ""};
    layer.layerObjects = {layerObject};
    layer.layerNotes = {LayerNote{"MyTank", "warning", "No model"}};
    CHECK(shapeOf(layer) ==
          R"({"object_count":1,"errors":0,"warnings":1,"edited":true,"message":"Copied",)"
          R"("map_ini":"Object MyTank\nEnd\n","map_str":"","objects":[{"name":"MyTank","layer":"map",)"
          R"("parent":"AmericaTankCrusader","display_text":"","model":"","command_set":"MyTankSet",)"
          R"("build_cost":900,"build_time":10.0,"scale":1.0,"tint":[1.0,0.5,0.25],"max_health":0.0,"armor":"",)"
          R"("map_changed":"","changed_slots":"","weapons":[{"slot":"PRIMARY","weapon":"MyGun","map_weapon":true,)"
          R"("damage":40.0},{"slot":"SECONDARY","weapon":"Gun","map_weapon":false}],)"
          R"("buttons":[{"slot":1,"button":"Command_Stop"}]}],)"
          R"("notes":[{"object":"MyTank","level":"warning","text":"No model"}]})");
}

TEST_CASE("Agent JSON: the map's slot rules") {
    CHECK(shapeOf(MapSlotRules{}) == R"({"slots":[],"rules":[],"problem":""})");
    MapSlotRules mapSlotRules;
    mapSlotRules.slots = {
        MapSlot{1, "map", true, "FactionChina;FactionGLA", false, "medium", true, "1;2", "2", "none", "0"}};
    mapSlotRules.rules = {MapRule{"general_powers", "off"}, MapRule{"victory", "triggers"}};
    mapSlotRules.problem = "map_slots: no slot a human may take";
    CHECK(shapeOf(mapSlotRules) ==
          R"({"slots":[{"position":1,"controller":"map","controller_locked":true,"factions":"FactionChina;FactionGLA",)"
          R"("faction_hidden":false,"difficulty":"medium","difficulty_locked":true,"start_positions":"1;2",)"
          R"("teams":"2","starting_objects":"none","starting_money":"0"}],)"
          R"("rules":[{"key":"general_powers","value":"off"},{"key":"victory","value":"triggers"}],)"
          R"("problem":"map_slots: no slot a human may take"})");
}

TEST_CASE("Agent JSON: the scripts tree and one script") {
    ScriptEntry group{1, "group", "Intro", "Intro", true, false, std::nullopt, 0};
    ScriptEntry
        script{2, "script", "Start", "Start", true, false, ScriptSummary{true, true, true, false, 5, 2, 1, 3, 0}, 1};
    // A script has its summary, a group none.
    CHECK(shapeOf(group) == R"({"id":1,"kind":"group","name":"Intro","label":"Intro","active":true,"subroutine":false,)"
                            R"("problems":0})");
    CHECK(shapeOf(script) ==
          R"({"id":2,"kind":"script","name":"Start","label":"Start","active":true,"subroutine":false,)"
          R"("one_shot":true,"easy":true,"normal":true,"hard":false,"delay_seconds":5,"conditions":2,)"
          R"("or_blocks":1,"actions":3,"false_actions":0,"problems":1})");

    ScriptPlayer scriptPlayer;
    scriptPlayer.id = 3;
    scriptPlayer.name = "Player_1";
    scriptPlayer.label = "Player_1";
    scriptPlayer.groups = 1;
    scriptPlayer.scripts = 2;
    scriptPlayer.scriptItems = {script, ScriptGroup{group, {script}}};
    ScriptTree scriptTree{{ScriptHint{"empty", "No scripts.", ""}}, {scriptPlayer}};
    const auto text = shapeOf(scriptTree);
    CHECK(text.rfind(R"({"hints":[{"topic":"empty","text":"No scripts.","source":""}],"players":[{"id":3,"side":0,)",
                     0) == 0);
    // The items: a script as it is, a group with its "scripts".
    const auto items = Json::parse(text).at("players").at(0).at("items");
    CHECK(items.size() == 2);
    CHECK_FALSE(items.at(0).contains("scripts"));
    CHECK(items.at(1).at("scripts").size() == 1);
    CHECK(items.at(1).at("kind") == "group");

    // Parts: a value has its parameter type and what it stores.
    CHECK(shapeOf(ScriptPart{"Spawn ", false, "", ""}) == R"({"text":"Spawn ","value":false})");
    CHECK(shapeOf(ScriptPart{"Tank", true, "OBJECT", "AmericaTank"}) ==
          R"({"text":"Tank","value":true,"parameter_type":"OBJECT","raw":"AmericaTank"})");

    ScriptLine scriptLine{12, "TEAM_DESTROYED", "Team destroyed", "known", "", "Team is destroyed", {}};
    ScriptDetail scriptDetail;
    scriptDetail.id = 2;
    scriptDetail.playerId = 3;
    scriptDetail.groupId = 1;
    scriptDetail.kind = "script";
    scriptDetail.name = "Start";
    scriptDetail.content = ScriptSections{{{scriptLine, scriptLine}, {scriptLine}}, {scriptLine}, {}};
    const auto detail = Json::parse(shapeOf(scriptDetail));
    CHECK(detail.at("if").size() == 2);  // OR blocks
    CHECK(detail.at("if").at(0).size() == 2);  // AND-ed conditions
    CHECK(detail.at("then").at(0).at("internal_name") == "TEAM_DESTROYED");
    CHECK(detail.at("else").empty());
    CHECK_FALSE(detail.contains("scripts"));
    std::string order;
    const Json scriptDetailJson = scriptDetail;
    for (const auto& item: scriptDetailJson.items()) {
        order += item.key() + " ";
    }
    CHECK(order == "id player_id group_id kind name label comment condition_comment action_comment active one_shot "
                   "easy normal hard subroutine delay_seconds problem hints if then else ");
    scriptDetail.kind = "group";
    scriptDetail.content = GroupMembers{{ScriptReference{2, "Start", "Start"}}};
    const auto groupDetail = shapeOf(scriptDetail);
    CHECK(groupDetail.find(R"("hints":[],"scripts":[{"id":2,"name":"Start","label":"Start"}]})") != std::string::npos);
}

TEST_CASE("Agent JSON: the END triggers and the function table") {
    TriggerOverview triggerOverview;
    triggerOverview.triggerCategories = {TriggerCategory{"Oil", 1, true}};
    triggerOverview.triggerSummaries = {TriggerSummary{"Oil income", "Oil", true, true, "", 1, 0, 2, 1, true, true, 3}};
    triggerOverview.triggerVariables = {TriggerVariable{"Tension", "integer", "0", "", true}};
    triggerOverview.predefinedVariables = {
        PredefinedVariable{"DepositAmount[object_type(\"Oil\")]", "Oil", "1000", "", "", false}};
    triggerOverview.triggerSetErrors = {TriggerSetError{"Oil income", "actions/1", 5, 20, "not an integer"}};
    // The last test play's runtime errors: one of a trigger, one of a start value (no trigger).
    triggerOverview.triggerRunErrors = {
        TriggerRunError{"Oil income", "Oil income", "actions/0", 4, 9, 22, 300, "overflow", "Trigger failed"},
        TriggerRunError{"", "Tension", "variables/0", 1, 26, 10, 0, "overflow", "The start values failed"}};
    // Raw strings holding \" stay out of the CHECK macro: the preprocessor of older MSVC (14.42) breaks them there.
    const std::string_view expectedTriggerOverview =
        R"({"categories":[{"name":"Oil","triggers":1,"purple":true}],"triggers":[{"name":"Oil income",)"
        R"("category":"Oil","enabled":true,"initially_on":true,"comment":"","events":1,"conditions":0,)"
        R"("actions":2,"errors":1,"purple":true,"failed":true,"run_order":3}],"variables":[{"name":"Tension","type":"integer",)"
        R"("initial_value":"0","error":"","purple":true}],"predefined":[{"reference":)"
        R"("DepositAmount[object_type(\"Oil\")]","label":"Oil","default_value":"1000","initial_value":"",)"
        R"("error":"","purple":false}],"errors":[{"subject":"Oil income","line_path":"actions/1","line":5,)"
        R"("column":20,"message":"not an integer"}],"run_errors":[{"trigger":"Oil income","subject":"Oil income",)"
        R"("line_path":"actions/0","line":4,"column":9,"length":22,"frame":300,"kind":"overflow",)"
        R"("message":"Trigger failed"},{"trigger":"","subject":"Tension","line_path":"variables/0","line":1,)"
        R"("column":26,"length":10,"frame":0,"kind":"overflow","message":"The start values failed"}]})";
    CHECK(shapeOf(triggerOverview) == expectedTriggerOverview);

    // A part: plain text, or a piece of the argument at its path.
    CHECK(shapeOf(TriggerPart{"Every ", "", "", "", ""}) == R"({"text":"Every "})");
    CHECK(shapeOf(TriggerPart{"5", "events/0/argument/0", "integer", "argument", "5"}) ==
          R"({"text":"5","path":"events/0/argument/0","type":"integer","slot":"argument","text_form":"5"})");

    TriggerDetail triggerDetail;
    triggerDetail.name = "Oil income";
    triggerDetail.category = "Oil";
    triggerDetail.text = "trigger \"Oil income\" {\n}\n";
    triggerDetail.triggerLines = {TriggerLine{"event",
                                              "events",
                                              "events/0",
                                              1,
                                              true,
                                              "time.every(5)",
                                              "Every 5 seconds of game time",
                                              "",
                                              "integer overflow",
                                              {TriggerPart{"Every ", "", "", "", ""}}}};
    triggerDetail.triggerLineErrors = {TriggerLineError{"events/0", 2, 3, 4, "bad"}};
    triggerDetail.failed = true;
    triggerDetail.triggerRunErrors = {
        TriggerRunError{"Oil income", "Oil income", "events/0", 2, 3, 4, 90, "out_of_range", "out"}};
    const std::string_view expectedTriggerDetail =
        R"({"name":"Oil income","category":"Oil","enabled":true,"initially_on":true,"comment":"",)"
        R"("text":"trigger \"Oil income\" {\n}\n","errors":0,"lines":[{"kind":"event","section":"events",)"
        R"j("path":"events/0","depth":1,"enabled":true,"text":"time.every(5)",)j"
        R"("phrase":"Every 5 seconds of game time","error":"","run_error":"integer overflow",)"
        R"("parts":[{"text":"Every "}]}],)"
        R"("error_list":[{"line_path":"events/0","line":2,"column":3,"length":4,"message":"bad"}],"failed":true,)"
        R"("run_errors":[{"trigger":"Oil income","subject":"Oil income","line_path":"events/0","line":2,)"
        R"("column":3,"length":4,"frame":90,"kind":"out_of_range","message":"out"}]})";
    CHECK(shapeOf(triggerDetail) == expectedTriggerDetail);

    CHECK(
        shapeOf(TriggerFunction{"time.every",
                                "event",
                                "Time",
                                "Every",
                                "Every 5 seconds of game time",
                                "",
                                "",
                                {"integer"},
                                "",
                                "time.every(5)"}) ==
        R"({"id":"time.every","kind":"event","category":"Time","name":"Every","phrase":"Every 5 seconds of game time",)"
        R"j("hint":"","help":"","parameters":["integer"],"returns":"","default":"time.every(5)"})j");
}

TEST_CASE("Agent JSON: endpoints, refusals and the answers of commands") {
    CHECK(shapeOf(Endpoint{"GET", "/state", "", ""}) == R"({"method":"GET","path":"/state"})");
    CHECK(shapeOf(Endpoint{"POST", "/command", "wait=none", "one command line"}) ==
          R"({"method":"POST","path":"/command","query":"wait=none","body":"one command line"})");

    CHECK(shapeOf(Failure{"too_large", std::nullopt, std::nullopt}) == R"({"ok":false,"error":"too_large"})");
    CHECK(shapeOf(Failure{"not_found", "no such path", std::nullopt}) ==
          R"({"ok":false,"error":"not_found","message":"no such path"})");
    CHECK(shapeOf(Failure{"error:no_map", std::nullopt, "No map is open"}) ==
          R"({"ok":false,"error":"error:no_map","note":"No map is open"})");

    WaitAnswer waitAnswer;
    waitAnswer.done = true;
    waitAnswer.editorState.pendingJobs = 1;
    CHECK(shapeOf(waitAnswer) == R"({"ok":true,"done":true,"state":{"pending_jobs":1}})");
    waitAnswer.ok = false;
    waitAnswer.error = "error:refused";
    waitAnswer.note = "No such object";
    waitAnswer.object = 42;
    CHECK(shapeOf(waitAnswer) == R"({"ok":false,"done":true,"error":"error:refused","note":"No such object",)"
                                 R"("object":42,"state":{"pending_jobs":1}})");
}

TEST_CASE("Agent JSON: a missing field is an error of nlohmann's") {
    CHECK_THROWS_AS(Json::parse(R"({"state":"idle"})").get<StatusState>(), nlohmann::json::out_of_range);
    CHECK_THROWS_AS(Json::parse(R"({"name":1,"display_name":"","team":"","neutral":false,"start":0})").get<Player>(),
                    nlohmann::json::type_error);
}
