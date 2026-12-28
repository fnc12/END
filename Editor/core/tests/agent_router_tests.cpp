// The agent server's router (agent/agent_router.h) against fakes of the editor and the store's
// readers: which answer each request gets (status, the JSON around the models), what a command's
// answer says once its work is done, and that an exception while answering is a 500 answer, not a
// stopped update. No sockets, no store, no clock: the time is passed in.
#include "agent/agent_router.h"
#include "agent/json/json.h"
#include "agent/json/terrain_json.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <chrono>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace end_editor::agent;

namespace {
    class FakeEditorControl : public EditorControl {
      public:
        std::string runCommand(std::string_view command) override {
            this->commands.emplace_back(command);
            if (this->whileRunning) {
                this->whileRunning();
            }
            return this->result;
        }

        bool settled(Until until) const override {
            return until == Until::none || this->workDone;
        }

        std::size_t pendingJobCount() const override {
            return this->pendingJobs;
        }

        std::string triggerSetText() const override {
            return "etg 1\n";
        }

        std::vector<std::string> mapCameoNames() const override {
            return {"ShipButton"};
        }

        std::optional<MapCameo> mapCameo(std::string_view imageName, std::string& error) const override {
            if (imageName != "ShipButton") {
                error = "no ModelCameo " + std::string(imageName);
                return std::nullopt;
            }
            return MapCameo{"ShipButton", 60, 48, 900, {"AVPTBoat"}, {}, "iVBORw0KGgo="};
        }

        std::vector<std::string> commands;

        std::function<void()> whileRunning;  // what the command changes in the store

        std::string result;

        bool workDone = true;

        std::size_t pendingJobs = 0;
    };

    class FakeStateReader : public StateReader {
      public:
        EditorState editorState() const override {
            if (this->throwing) {
                throw std::runtime_error("the store is gone");
            }
            return this->state;
        }

        EditorState state;

        bool throwing = false;
    };

    class FakeMapReader : public MapReader {
      public:
        std::vector<MapObject> mapObjects(std::string_view templateName) const override {
            this->templateNames.emplace_back(templateName);
            return {MapObject{5, "TestTree", "model", 1, 2, 0, 0, 0, "", 0, 0}};
        }

        std::optional<MapObjectDetail> mapObjectDetail(std::int64_t id) const override {
            if (id != 5) {
                return std::nullopt;
            }
            return MapObjectDetail{MapObject{5, "TestTree", "model", 1, 2, 0, 0, 0, "", 0, 0}, {}};
        }

        std::vector<std::int64_t> selection() const override {
            return {5, 7};
        }

        std::vector<Player> players() const override {
            return {Player{"Player_1", "Player 1", "teamPlayer_1", false, 1}};
        }

        Layer layer() const override {
            // A model nlohmann cannot read: a stand-in for any of its exceptions.
            static_cast<void>(Json(42).get<std::string>());
            return {};
        }

        std::vector<PolygonTrigger> polygonTriggers(std::string_view search) const override {
            this->polygonSearches.emplace_back(search);
            return {PolygonTrigger{12,
                                   "Strait",
                                   "area",
                                   false,
                                   false,
                                   0,
                                   "",
                                   true,
                                   true,
                                   {{0, 0, 5}, {100, 0, 5}, {100, 50, 6}}}};
        }

        std::optional<PolygonTrigger> polygonTrigger(std::int64_t id) const override {
            if (id != 12) {
                return std::nullopt;
            }
            return PolygonTrigger{12,
                                  "Strait",
                                  "area",
                                  false,
                                  false,
                                  0,
                                  "",
                                  true,
                                  true,
                                  {{0, 0, 5}, {100, 0, 5}, {100, 50, 6}}};
        }

        std::optional<MapSlotRules> mapSlotRules() const override {
            if (!this->mapOpen) {
                return std::nullopt;
            }
            return MapSlotRules{{MapSlot{0, "human", true, "FactionAmerica", true, "", false, "none", "1;2", "none", "5000"}},
                                {MapRule{"victory", "triggers"}},
                                ""};
        }

        std::optional<MapProperties> mapProperties() const override {
            if (!this->mapOpen) {
                return std::nullopt;
            }
            return MapProperties{"MAP:Strait", "Strait (2)", "map.str", 2, true, {{"mapName", "string", "MAP:Strait"}}};
        }

        std::vector<MapString> mapStrings() const override {
            return {MapString{"MAP:Strait", "Strait", false, "map name"}};
        }

        bool mapOpen = true;
        mutable std::vector<std::string> templateNames;
        mutable std::vector<std::string> polygonSearches;
    };

    class FakeCatalogReader : public CatalogReader {
      public:
        std::vector<MapEntry> maps(std::string_view search) const override {
            return {MapEntry{"maps/" + std::string(search) + ".map", std::string(search), "MapsZH.big"}};
        }

        std::vector<TemplateEntry> templates(std::string_view) const override {
            return {};
        }

        std::vector<TerrainTexture> terrainTextures(std::string_view search) const override {
            return {TerrainTexture{"Grass" + std::string(search),
                                   "TGrass.tga",
                                   "GRASS_ACCENT",
                                   false,
                                   false,
                                   true,
                                   64,
                                   8,
                                   0x5a7a3c,
                                   "GrassType1 help",
                                   120,
                                   false,
                                   "atlas_space"}};
        }

        std::optional<TerrainTextureUsage> terrainTextureUsage() const override {
            return TerrainTextureUsage{64, 616, 42932736, 67108864, true, 616, 30, 900, "atlas_space", 64};
        }

        std::optional<NewMapDefaults> newMapDefaults() const override {
            if (!this->gameOpen) {
                return std::nullopt;
            }
            return NewMapDefaults{100, 100, 30, 10, "GrassType1", 2, 7, 15, 1024, {100, 1000}, 16777216};
        }

        bool gameOpen = true;
    };

    class FakeScriptReader : public ScriptReader {
      public:
        ScriptTree scriptTree(std::string_view) const override {
            return ScriptTree{{ScriptHint{"empty", "No scripts.", ""}}, {}};
        }

        std::optional<ScriptDetail> scriptDetail(std::int64_t) const override {
            return std::nullopt;
        }
    };

    class FakeTriggerReader : public TriggerReader {
      public:
        TriggerOverview triggerOverview() const override {
            TriggerOverview triggerOverview;
            triggerOverview.triggerCategories = {TriggerCategory{"Oil", 1, true}};
            return triggerOverview;
        }

        std::optional<TriggerDetail> triggerDetail(std::string_view) const override {
            return std::nullopt;
        }

        std::vector<TriggerFunction> triggerFunctions(std::string_view search) const override {
            return {TriggerFunction{std::string(search), "event", "", "", "", "", "", {}, "", ""}};
        }
    };

    class FakeTerrainReader : public TerrainReader {
      public:
        std::optional<TerrainSummary> terrainSummary() const override {
            if (!this->mapOpen) {
                return std::nullopt;
            }
            TerrainSummary terrainSummary;
            terrainSummary.heightMapVersion = 4;
            terrainSummary.blendTileVersion = 8;
            terrainSummary.width = 5;
            terrainSummary.height = 4;
            terrainSummary.border = 1;
            terrainSummary.boundaries = {TerrainBoundary{3, 2}};
            terrainSummary.textureClasses = {TerrainTextureClass{"TestGrass", 0, 1, 1, 19}};
            terrainSummary.terrainPassability = TerrainPassability{2, 1, 1};
            return terrainSummary;
        }

        std::optional<TerrainPoint> terrainPoint(double x, double y) const override {
            if (x < -10 || y < -10) {
                return std::nullopt;
            }
            TerrainPoint terrainPoint;
            terrainPoint.x = x;
            terrainPoint.y = y;
            terrainPoint.cellX = 1;
            terrainPoint.cellY = 1;
            terrainPoint.textureClass = "TestGrass";
            terrainPoint.cliff = true;
            terrainPoint.cliffInfoIndex = 2;
            terrainPoint.cliffTextureClass = "TestRock";
            return terrainPoint;
        }

        std::optional<MapSnapshot> mapSnapshot(const GetMapSnapshot& getMapSnapshot) const override {
            if (!this->mapOpen) {
                return std::nullopt;
            }
            const auto& snapshotLayers = getMapSnapshot.snapshotLayers;
            const auto asked = [&](SnapshotLayer snapshotLayer) {
                return std::find(snapshotLayers.begin(), snapshotLayers.end(), snapshotLayer) != snapshotLayers.end();
            };
            MapSnapshot mapSnapshot;
            mapSnapshot.snapshotInfo = SnapshotInfo{"Test", 5, 4, 1, 0, 0, 30, 20, 0, 10};
            if (asked(SnapshotLayer::water)) {
                mapSnapshot.water = std::vector<SnapshotWaterArea>{
                    SnapshotWaterArea{1, "Sea", false, 6, {{0, 0, 6}, {30, 0, 6}, {30, 20, 6}}, 3}};
                mapSnapshot.cellsUnderWater = 3;
            }
            if (asked(SnapshotLayer::heights)) {
                mapSnapshot.heights =
                    SnapshotHeights{getMapSnapshot.grid.value_or(2), 0, 0, 2, 1, {0, 1.25}, {0.5, 2.5}, {1.25, 5}};
            }
            if (asked(SnapshotLayer::passability)) {
                mapSnapshot.passability = SnapshotPassability{getMapSnapshot.grid.value_or(2), {".#"}, 1, 0, 5, 1};
            }
            return mapSnapshot;
        }

        bool mapOpen = true;
    };

    // The router with its fakes; `now` is the test's clock.
    struct RouterFixture {
        FakeEditorControl fakeEditorControl;

        FakeStateReader fakeStateReader;

        FakeMapReader fakeMapReader;

        FakeCatalogReader fakeCatalogReader;

        FakeScriptReader fakeScriptReader;

        FakeTriggerReader fakeTriggerReader;

        FakeTerrainReader fakeTerrainReader;

        AgentRouter agentRouter{fakeEditorControl,
                                fakeStateReader,
                                fakeMapReader,
                                fakeCatalogReader,
                                fakeScriptReader,
                                fakeTriggerReader,
                                fakeTerrainReader};

        std::chrono::steady_clock::time_point now{std::chrono::seconds(100)};

        Reply reply(const Request& request) {
            auto routeOutcome = this->agentRouter.route(request, this->now);
            REQUIRE(std::holds_alternative<Reply>(routeOutcome));
            return std::get<Reply>(std::move(routeOutcome));
        }

        PendingAnswer pending(const Request& request) {
            auto routeOutcome = this->agentRouter.route(request, this->now);
            REQUIRE(std::holds_alternative<PendingAnswer>(routeOutcome));
            return std::get<PendingAnswer>(std::move(routeOutcome));
        }
    };

    Json bodyOf(const Reply& reply) {
        return Json::parse(reply.body);
    }

    EditorState stateWithNote(std::int64_t noteSerial, std::string_view noteKind, std::int64_t objectRevision) {
        EditorState editorState;
        MapEditorState mapEditorState;
        mapEditorState.note = "No such object";
        mapEditorState.noteKind = std::string(noteKind);
        mapEditorState.noteSerial = noteSerial;
        editorState.mapEditorState = mapEditorState;
        MapState mapState;
        mapState.objectRevision = objectRevision;
        mapState.lastObject = 9;
        editorState.mapState = mapState;
        return editorState;
    }
}

TEST_CASE("Agent router: reads answered from the readers, wrapped in ok") {
    RouterFixture routerFixture;

    auto reply = routerFixture.reply(GetHelp{});
    CHECK(reply.status == 200);
    auto body = bodyOf(reply);
    CHECK(body.at("ok") == true);
    CHECK(body.at("server") == "END Editor agent server");
    CHECK(body.at("endpoints").size() == 28);
    CHECK(body.at("endpoints").at(0).at("path") == "/command");
    CHECK(body.at("endpoints").at(2).dump() == R"({"method":"GET","path":"/state"})");

    routerFixture.fakeStateReader.state.statusState = StatusState{"idle", "", "", 0, 0};
    routerFixture.fakeEditorControl.pendingJobs = 3;
    CHECK(routerFixture.reply(GetState{}).body ==
          R"({"ok":true,"state":{"status":{"state":"idle","message":"","game_dir":"","object_count":0,"revision":0},)"
          R"("pending_jobs":3}})");

    reply = routerFixture.reply(GetMapObjects{"TestTree"});
    CHECK(routerFixture.fakeMapReader.templateNames == std::vector<std::string>{"TestTree"});
    CHECK(bodyOf(reply).at("objects").at(0).at("template") == "TestTree");
    CHECK(routerFixture.reply(GetMapObject{5}).body.rfind(R"({"ok":true,"object":{"id":5,)", 0) == 0);
    CHECK(routerFixture.reply(GetSelection{}).body == R"({"ok":true,"ids":[5,7]})");
    CHECK(bodyOf(routerFixture.reply(GetPlayers{})).at("players").at(0).at("display_name") == "Player 1");
    CHECK(bodyOf(routerFixture.reply(GetMaps{"desert"})).at("maps").at(0).at("path") == "maps/desert.map");
    CHECK(routerFixture.reply(GetTemplates{"x"}).body == R"({"ok":true,"templates":[]})");
    // The New Map sheet's list and defaults (step 16).
    CHECK(routerFixture.reply(GetTerrainTextures{"Type1"}).body ==
          R"({"ok":true,"textures":[{"name":"GrassType1","texture":"TGrass.tga","class":"GRASS_ACCENT",)"
          R"("blend_edges":false,"restrict_construction":false,"available":true,"tiles":64,"tile_width":8,)"
          R"("color":"#5a7a3c","help":"GrassType1 help","map_cells":120,"fits":false,"refused_by":"atlas_space"}],)"
          R"("usage":{"atlas_percent":64,"atlas_slots":616,"atlas_area":42932736,"atlas_area_total":67108864,)"
          R"("atlas_fits":true,"source_tiles":616,"texture_classes":30,"blend_tiles":900,)"
          R"("closest_limit":"atlas_space","closest_percent":64}})");
    CHECK(routerFixture.reply(GetNewMapDefaults{}).body ==
          R"({"ok":true,"new_map":{"width":100,"height":100,"border":30,"base_height":10.0,"texture":"GrassType1",)"
          R"("start_positions":2,"water_height":7,"sides":15,"largest_side":1024,"size_presets":[100,1000],)"
          R"("transfer_limit":16777216}})");
    CHECK(routerFixture.reply(GetScripts{""}).body ==
          R"({"ok":true,"scripts":{"hints":[{"topic":"empty","text":"No scripts.","source":""}],"players":[]}})");
    // The trigger overview's lists are the answer's own fields.
    CHECK(routerFixture.reply(GetTriggers{}).body ==
          R"({"ok":true,"categories":[{"name":"Oil","triggers":1,"purple":true}],"triggers":[],"variables":[],)"
          R"("predefined":[],"errors":[],"run_errors":[]})");
    CHECK(routerFixture.reply(GetTriggerSet{}).body == R"({"ok":true,"text":"etg 1\n"})");
    CHECK(routerFixture.reply(GetMapCameos{}).body == R"({"ok":true,"images":["ShipButton"]})");
    CHECK(routerFixture.reply(GetMapCameo{"ShipButton"}).body ==
          R"({"ok":true,"cameo":{"image":"ShipButton","width":60,"height":48,"model_pixels":900,"models":["AVPTBoat"],)"
          R"("warnings":[],"png_base64":"iVBORw0KGgo="}})");
    CHECK(bodyOf(routerFixture.reply(GetTriggerFunctions{"time"})).at("functions").at(0).at("id") == "time");
    const auto polygonTriggers = bodyOf(routerFixture.reply(GetPolygonTriggers{"str"}));
    CHECK(routerFixture.fakeMapReader.polygonSearches == std::vector<std::string>{"str"});
    CHECK(polygonTriggers.at("polygon_triggers").at(0).at("name") == "Strait");
    CHECK(polygonTriggers.at("polygon_triggers").at(0).at("points").dump() == "[[0,0,5],[100,0,5],[100,50,6]]");
    CHECK(routerFixture.reply(GetPolygonTrigger{12}).body.rfind(R"({"ok":true,"polygon_trigger":{"id":12,)", 0) == 0);
    CHECK(
        routerFixture.reply(GetMapProperties{}).body ==
        R"json({"ok":true,"properties":{"map_name":"MAP:Strait","list_name":"Strait (2)","list_name_source":"map.str",)json"
        R"json("start_positions":2,"purple":true,"world_info":[{"key":"mapName","type":"string","value":"MAP:Strait"}]}})json");
    CHECK(routerFixture.reply(GetMapSlotRules{}).body ==
          R"({"ok":true,"slot_rules":{"slots":[{"position":0,"controller":"human","controller_locked":true,)"
          R"("factions":"FactionAmerica","faction_hidden":true,"difficulty":"","difficulty_locked":false,)"
          R"("start_positions":"none","teams":"1;2","starting_objects":"none","starting_money":"5000"}],)"
          R"("rules":[{"key":"victory","value":"triggers"}],"problem":""}})");
    CHECK(routerFixture.reply(GetMapStrings{}).body ==
          R"({"ok":true,"strings":[{"label":"MAP:Strait","text":"Strait","game_label":false,"used_by":"map name"}]})");
}

TEST_CASE("Agent router: what is not there is a 404, a request that cannot be read its refusal") {
    RouterFixture routerFixture;
    auto reply = routerFixture.reply(GetMapObject{6});
    CHECK(reply.status == 404);
    CHECK(reply.body == R"({"ok":false,"error":"no_object","message":"no map object with that id"})");
    routerFixture.fakeCatalogReader.gameOpen = false;
    reply = routerFixture.reply(GetNewMapDefaults{});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_game");
    reply = routerFixture.reply(GetScript{1});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_script");
    reply = routerFixture.reply(GetTrigger{"Nope"});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_trigger");
    reply = routerFixture.reply(GetMapCameo{"Nope"});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_cameo");
    reply = routerFixture.reply(GetPolygonTrigger{13});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_polygon_trigger");
    routerFixture.fakeMapReader.mapOpen = false;
    reply = routerFixture.reply(GetMapProperties{});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_map");
    reply = routerFixture.reply(GetMapSlotRules{});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_map");

    reply = routerFixture.agentRouter.refuse(Refusal{405, "method_not_allowed", "use GET"});
    CHECK(reply.status == 405);
    CHECK(reply.body == R"({"ok":false,"error":"method_not_allowed","message":"use GET"})");
}

TEST_CASE("Agent router: a command refused at once is a 400 with the editor's new note") {
    RouterFixture routerFixture;
    routerFixture.fakeStateReader.state = stateWithNote(1, "info", 0);
    routerFixture.fakeEditorControl.result = "error:no_map";
    routerFixture.fakeEditorControl.whileRunning = [&routerFixture] {
        routerFixture.fakeStateReader.state = stateWithNote(2, "error", 0);
    };
    auto reply = routerFixture.reply(RunCommand{"map.place\tTestTree\t1\t1\t0\t"});
    CHECK(routerFixture.fakeEditorControl.commands == std::vector<std::string>{"map.place\tTestTree\t1\t1\t0\t"});
    CHECK(reply.status == 400);
    CHECK(reply.body == R"({"ok":false,"error":"error:no_map","note":"No such object"})");

    // No new note: only the error code.
    routerFixture.fakeEditorControl.whileRunning = nullptr;
    reply = routerFixture.reply(RunCommand{"map.fly"});
    CHECK(reply.status == 400);
    CHECK(reply.body == R"({"ok":false,"error":"error:no_map"})");
}

TEST_CASE("Agent router: a command is answered once its work is done") {
    RouterFixture routerFixture;
    routerFixture.fakeStateReader.state = stateWithNote(1, "info", 10);
    const auto pendingAnswer = routerFixture.pending(RunCommand{"map.place\tTestTree\t1\t1\t0\t"});
    CHECK(pendingAnswer.until == Until::work);
    CHECK(pendingAnswer.deadline == routerFixture.now + defaultTimeout);
    CHECK(pendingAnswer.commandMarks == CommandMarks{1, 10});

    // Not done, time not up: it waits.
    routerFixture.fakeEditorControl.workDone = false;
    CHECK_FALSE(routerFixture.agentRouter.answer(pendingAnswer, routerFixture.now));

    // Done: the object it made (the revision moved), no note (the serial did not).
    routerFixture.fakeEditorControl.workDone = true;
    routerFixture.fakeStateReader.state = stateWithNote(1, "info", 11);
    auto reply = routerFixture.agentRouter.answer(pendingAnswer, routerFixture.now);
    REQUIRE(reply);
    CHECK(reply->status == 200);
    auto body = bodyOf(*reply);
    CHECK(body.at("ok") == true);
    CHECK(body.at("done") == true);
    CHECK(body.at("object") == 9);
    CHECK_FALSE(body.contains("note"));
    CHECK(body.at("state").at("map").at("object_revision") == 11);

    // Refused when it ran: an error note is a 409.
    routerFixture.fakeStateReader.state = stateWithNote(2, "error", 10);
    reply = routerFixture.agentRouter.answer(pendingAnswer, routerFixture.now);
    REQUIRE(reply);
    CHECK(reply->status == 409);
    body = bodyOf(*reply);
    CHECK(body.at("ok") == false);
    CHECK(body.at("error") == "error:refused");
    CHECK(body.at("note") == "No such object");
    CHECK_FALSE(body.contains("object"));

    // An info note is said, and it is not a refusal.
    routerFixture.fakeStateReader.state = stateWithNote(2, "info", 10);
    reply = routerFixture.agentRouter.answer(pendingAnswer, routerFixture.now);
    REQUIRE(reply);
    CHECK(reply->status == 200);
    CHECK(bodyOf(*reply).at("note") == "No such object");
}

TEST_CASE("Agent router: wait=none and a time that is up answer 202, not done") {
    RouterFixture routerFixture;
    routerFixture.fakeEditorControl.workDone = false;
    const auto quick = routerFixture.pending(RunCommand{"map.undo", Until::work, std::chrono::milliseconds(0)});
    CHECK(quick.until == Until::none);
    auto reply = routerFixture.agentRouter.answer(quick, routerFixture.now);
    REQUIRE(reply);
    CHECK(reply->status == 202);
    CHECK(reply->body == R"({"ok":true,"done":false,"state":{"pending_jobs":0}})");

    const auto waiting = routerFixture.pending(Wait{Until::models, std::chrono::milliseconds(50)});
    CHECK_FALSE(waiting.commandMarks);
    CHECK_FALSE(routerFixture.agentRouter.answer(waiting, routerFixture.now + std::chrono::milliseconds(49)));
    reply = routerFixture.agentRouter.answer(waiting, routerFixture.now + std::chrono::milliseconds(50));
    REQUIRE(reply);
    CHECK(reply->status == 202);
    CHECK(bodyOf(*reply).at("done") == false);

    // A wait whose work is done: 200, done, no command fields.
    routerFixture.fakeEditorControl.workDone = true;
    reply = routerFixture.agentRouter.answer(waiting, routerFixture.now);
    REQUIRE(reply);
    CHECK(reply->status == 200);
    CHECK(reply->body == R"({"ok":true,"done":true,"state":{"pending_jobs":0}})");
}

TEST_CASE("Agent router: an exception while answering is a 500 answer") {
    RouterFixture routerFixture;
    // nlohmann's.
    auto reply = routerFixture.reply(GetLayer{});
    CHECK(reply.status == 500);
    auto body = bodyOf(reply);
    CHECK(body.at("ok") == false);
    CHECK(body.at("error") == "json_error");
    CHECK(body.at("message").get<std::string>().find("type must be string") != std::string::npos);

    // Any other, here the store's: also while a waiting command is answered.
    routerFixture.fakeStateReader.throwing = true;
    reply = routerFixture.reply(GetState{});
    CHECK(reply.status == 500);
    CHECK(reply.body == R"({"ok":false,"error":"internal_error","message":"the store is gone"})");
    reply = routerFixture.reply(RunCommand{"map.undo"});
    CHECK(reply.status == 500);
    CHECK(routerFixture.fakeEditorControl.commands.empty());  // the store failed before it was sent
    const auto answer = routerFixture.agentRouter.answer(PendingAnswer{Until::work, routerFixture.now, CommandMarks{}},
                                                         routerFixture.now);
    REQUIRE(answer);
    CHECK(answer->status == 500);
}

TEST_CASE("Agent router: the terrain model and one point of it") {
    RouterFixture routerFixture;

    auto reply = routerFixture.reply(GetTerrain{});
    REQUIRE(reply.status == 200);
    auto json = bodyOf(reply);
    CHECK(json.at("ok") == true);
    CHECK(json.at("terrain").at("blend_tile_version") == 8);
    CHECK(json.at("terrain").at("boundaries").at(0).at("x") == 3);
    CHECK(json.at("terrain").at("texture_classes").at(0).at("name") == "TestGrass");
    CHECK(json.at("terrain").at("passability").at("painted_cells") == 1);
    CHECK(json.at("terrain").get<TerrainSummary>() == *routerFixture.fakeTerrainReader.terrainSummary());

    reply = routerFixture.reply(GetTerrainPoint{12.5, 7});
    REQUIRE(reply.status == 200);
    json = bodyOf(reply);
    CHECK(json.at("point").at("x") == 12.5);
    CHECK(json.at("point").at("texture_class") == "TestGrass");
    CHECK(json.at("point").at("cliff") == true);
    CHECK(json.at("point").at("cliff_info_index") == 2);
    CHECK(json.at("point").at("cliff_texture_class") == "TestRock");

    reply = routerFixture.reply(GetTerrainPoint{-100, 0});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "outside_map");

    CHECK(json.at("point").at("water").is_null());

    reply = routerFixture.reply(GetMapSnapshot{{SnapshotLayer::water}});
    REQUIRE(reply.status == 200);
    json = bodyOf(reply);
    CHECK(json.at("snapshot").at("info").at("playable") == Json::array({0.0, 0.0, 30.0, 20.0}));
    CHECK(json.at("snapshot").at("water").at("areas").at(0).at("name") == "Sea");
    CHECK(json.at("snapshot").at("water").at("areas").at(0).at("points").at(1) == Json::array({30, 0, 6}));
    CHECK(json.at("snapshot").at("water").at("cells_under_water") == 3);
    CHECK(json.at("snapshot").get<MapSnapshot>() ==
          *routerFixture.fakeTerrainReader.mapSnapshot(GetMapSnapshot{{SnapshotLayer::water}, {}, {}}));
    // The heights and the passability in blocks of the grid asked for.
    json = bodyOf(routerFixture.reply(GetMapSnapshot{{SnapshotLayer::heights, SnapshotLayer::passability}, 3, {}}));
    CHECK(json.at("snapshot").at("heights").at("grid") == 3);
    CHECK(json.at("snapshot").at("heights").at("origin") == Json::array({0.0, 0.0}));
    CHECK(json.at("snapshot").at("heights").at("highest") == Json::array({1.25, 5.0}));
    CHECK(json.at("snapshot").at("passability").at("rows") == Json::array({".#"}));
    CHECK(json.at("snapshot").at("passability").at("cliff_cells") == 1);
    CHECK(json.at("snapshot").at("passability").at("painted_cells") == 1);
    CHECK_FALSE(json.at("snapshot").contains("water"));
    CHECK(json.at("snapshot").get<MapSnapshot>() ==
          *routerFixture.fakeTerrainReader.mapSnapshot(
              GetMapSnapshot{{SnapshotLayer::heights, SnapshotLayer::passability}, 3, {}}));
    CHECK_FALSE(bodyOf(routerFixture.reply(GetMapSnapshot{})).at("snapshot").contains("water"));

    routerFixture.fakeTerrainReader.mapOpen = false;
    CHECK(routerFixture.reply(GetMapSnapshot{}).status == 404);
    reply = routerFixture.reply(GetTerrain{});
    CHECK(reply.status == 404);
    CHECK(bodyOf(reply).at("error") == "no_map");
    CHECK(routerFixture.reply(GetTerrainPoint{0, 0}).status == 404);
}
