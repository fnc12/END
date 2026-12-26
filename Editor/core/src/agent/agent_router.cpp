#include "agent/agent_router.h"

#include "agent/json/cameo_json.h"

#include "agent/json/answer_json.h"
#include "agent/json/catalog_json.h"
#include "agent/json/json_text.h"
#include "agent/json/layer_json.h"
#include "agent/json/map_object_json.h"
#include "agent/json/map_properties_json.h"
#include "agent/json/map_slot_rules_json.h"
#include "agent/json/player_json.h"
#include "agent/json/polygon_trigger_json.h"
#include "agent/json/script_json.h"
#include "agent/json/state_json.h"
#include "agent/json/terrain_json.h"
#include "agent/json/trigger_function_json.h"
#include "agent/json/trigger_json.h"
#include "overloaded.h"

#include <nlohmann/json.hpp>

#include <exception>
#include <utility>
#include <vector>

namespace end_editor::agent {

    namespace {
        // {"ok": true, ...}: a successful answer, its fields set after.
        Json success() {
            auto json = Json::object();
            json["ok"] = true;
            return json;
        }

        Reply jsonReply(int status, const Json& json) {
            return Reply{status, jsonText(json)};
        }

        Reply failed(int status, std::string_view error, std::string_view message) {
            return jsonReply(status, Json(Failure{std::string(error), std::string(message), std::nullopt}));
        }

        // An answer that could not be made: the agent sees why, the core goes on.
        Reply internalError(std::string_view error, const std::exception& exception) {
            return failed(500, error, exception.what());
        }

        CommandMarks commandMarksOf(const EditorState& editorState) {
            CommandMarks commandMarks;
            if (editorState.mapEditorState) {
                commandMarks.noteSerial = editorState.mapEditorState->noteSerial;
            }
            if (editorState.mapState) {
                commandMarks.objectRevision = editorState.mapState->objectRevision;
                commandMarks.polygonRevision = editorState.mapState->polygonRevision;
            }
            return commandMarks;
        }

        // GET /: what the server takes.
        std::vector<Endpoint> endpoints() {
            return {
                Endpoint{"POST",
                         "/command",
                         "wait=none|work|models (work), timeout=<ms> (30000)",
                         "one command line, tab separated, as editor_core_c.h lists them; in an argument \\n is a line "
                         "break, \\t a tab, \\\\ a backslash"},
                Endpoint{"GET", "/wait", "until=work|models (work), timeout=<ms> (30000)", ""},
                Endpoint{"GET", "/state", "", ""},
                Endpoint{"GET", "/map/objects", "template=<name> (all)", ""},
                Endpoint{"GET", "/map/objects/<id>", "", ""},
                Endpoint{"GET", "/map/selection", "", ""},
                Endpoint{"GET", "/map/players", "", ""},
                Endpoint{"GET", "/map/layer", "", ""},
                Endpoint{"GET", "/map/properties", "", ""},
                Endpoint{"GET",
                         "/map/slots",
                         "",
                         "the map's slot rules and map rules (map.slots.*, map.rules.set) and why the game cannot "
                         "play them"},
                Endpoint{"GET", "/map/strings", "", ""},
                Endpoint{"GET",
                         "/map/terrain",
                         "",
                         "the terrain model: sizes, boundaries, heights, texture classes, passability"},
                Endpoint{"GET",
                         "/map/terrain/at",
                         "x=<x>&y=<y> (world units)",
                         "one point: height, texture, indices, passability, the water area it is in"},
                Endpoint{"GET",
                         "/map/snapshot",
                         "layers=water (all built)",
                         "the map as structure: info and the water areas with their cells under water"},
                Endpoint{"GET", "/map/polygons", "search=<text> (all)", ""},
                Endpoint{"GET", "/map/polygons/<id>", "", ""},
                Endpoint{"GET", "/map/scripts", "search=<text> (all)", ""},
                Endpoint{"GET", "/map/scripts/<id>", "", ""},
                Endpoint{"GET", "/map/triggers", "", ""},
                Endpoint{"GET", "/map/triggers/<name>", "", ""},
                Endpoint{"GET", "/map/triggers.etg", "", ""},
                Endpoint{"GET", "/map/cameos", "", "the images the open map's ModelCameo blocks define"},
                Endpoint{"GET",
                         "/map/cameos/<image>",
                         "",
                         "that ModelCameo block drawn from the game's models as the game draws it: size, model "
                         "pixels, warnings, the picture as a base64 PNG"},
                Endpoint{"GET", "/triggers/functions", "search=<text> (all)", ""},
                Endpoint{"GET", "/maps", "search=<text>", ""},
                Endpoint{"GET", "/templates", "search=<text>", ""},
                Endpoint{"GET",
                         "/terrain/textures",
                         "search=<text> (all)",
                         "Terrain.ini's types: name, class, RestrictConstruction, whether the game has the image, "
                         "whether the open map could take it now (fits, refused_by); usage: how much of the engine's "
                         "terrain texture and texture limits the open map takes"},
                Endpoint{"GET",
                         "/new_map",
                         "",
                         "what map.new starts with: the New dialog's defaults, the Default Water height, the sizes "
                         "that fit the 16 MB .endmap transfer limit"},
            };
        }
    }

    AgentRouter::AgentRouter(EditorControl& editorControl,
                             StateReader& stateReader,
                             MapReader& mapReader,
                             CatalogReader& catalogReader,
                             ScriptReader& scriptReader,
                             TriggerReader& triggerReader,
                             TerrainReader& terrainReader) :
        editorControl(editorControl), stateReader(stateReader), mapReader(mapReader), catalogReader(catalogReader),
        scriptReader(scriptReader), triggerReader(triggerReader), terrainReader(terrainReader) {}

    RouteOutcome AgentRouter::route(const Request& request, std::chrono::steady_clock::time_point now) {
        try {
            return this->dispatch(request, now);
        } catch (const nlohmann::json::exception& exception) {
            return internalError("json_error", exception);
        } catch (const std::exception& exception) {
            return internalError("internal_error", exception);
        }
    }

    Reply AgentRouter::refuse(const Refusal& refusal) const {
        return failed(refusal.status, refusal.error, refusal.message);
    }

    std::optional<Reply> AgentRouter::answer(const PendingAnswer& pendingAnswer,
                                             std::chrono::steady_clock::time_point now) {
        try {
            return this->answerWhenSettled(pendingAnswer, now);
        } catch (const nlohmann::json::exception& exception) {
            return internalError("json_error", exception);
        } catch (const std::exception& exception) {
            return internalError("internal_error", exception);
        }
    }

    RouteOutcome AgentRouter::dispatch(const Request& request, std::chrono::steady_clock::time_point now) {
        return std::visit(Overloaded{[this, now](const RunCommand& runCommand) {
                                         return this->runCommand(runCommand, now);
                                     },
                                     [this, now](const Wait& wait) {
                                         return RouteOutcome(this->wait(wait, now));
                                     },
                                     [this](const auto& getRequest) {
                                         return RouteOutcome(this->reply(getRequest));
                                     }},
                          request);
    }

    RouteOutcome AgentRouter::runCommand(const RunCommand& runCommand, std::chrono::steady_clock::time_point now) {
        const auto before = commandMarksOf(this->stateReader.editorState());
        const auto result = this->editorControl.runCommand(runCommand.text);
        if (!result.empty()) {
            // A command refused at once: its error code, and the editor's note when it says why.
            Failure failure{result, std::nullopt, std::nullopt};
            const auto editorState = this->stateReader.editorState();
            if (editorState.mapEditorState && editorState.mapEditorState->noteSerial != before.noteSerial) {
                failure.note = editorState.mapEditorState->note;
            }
            return jsonReply(400, Json(failure));
        }
        // Answered after the update's work (answer()); 202 at once when it should not wait.
        auto until = runCommand.until;
        if (runCommand.timeout.count() == 0) {
            until = Until::none;
        }
        return PendingAnswer{until, now + runCommand.timeout, before};
    }

    PendingAnswer AgentRouter::wait(const Wait& wait, std::chrono::steady_clock::time_point now) const {
        return PendingAnswer{wait.until, now + wait.timeout, std::nullopt};
    }

    std::optional<Reply> AgentRouter::answerWhenSettled(const PendingAnswer& pendingAnswer,
                                                        std::chrono::steady_clock::time_point now) {
        const bool done = this->editorControl.settled(pendingAnswer.until);
        if (!done && now < pendingAnswer.deadline) {
            return std::nullopt;
        }
        const bool finished = done && pendingAnswer.until != Until::none;
        int status = 202;
        if (finished) {
            status = 200;
        }
        WaitAnswer waitAnswer;
        waitAnswer.editorState = this->editorState();
        waitAnswer.done = finished;
        if (pendingAnswer.commandMarks && finished) {
            // A command the editor refused when it ran (a team or an id the map does not have)
            // leaves an error note; one that changed objects names the last one it changed.
            const auto& before = *pendingAnswer.commandMarks;
            const auto after = commandMarksOf(waitAnswer.editorState);
            const auto& mapEditorState = waitAnswer.editorState.mapEditorState;
            const bool noted = mapEditorState && after.noteSerial != before.noteSerial;
            if (noted && mapEditorState->noteKind == "error") {
                status = 409;
                waitAnswer.ok = false;
                waitAnswer.error = "error:refused";
            }
            if (noted) {
                waitAnswer.note = mapEditorState->note;
            }
            const auto& mapState = waitAnswer.editorState.mapState;
            if (after.objectRevision != before.objectRevision && mapState && mapState->lastObject > 0) {
                waitAnswer.object = mapState->lastObject;
            }
            if (after.polygonRevision != before.polygonRevision && mapState && mapState->lastPolygon != 0) {
                waitAnswer.polygonTrigger = mapState->lastPolygon;
            }
        }
        return jsonReply(status, Json(waitAnswer));
    }

    EditorState AgentRouter::editorState() const {
        auto editorState = this->stateReader.editorState();
        editorState.pendingJobs = std::int64_t(this->editorControl.pendingJobCount());
        return editorState;
    }

    Reply AgentRouter::reply(const GetHelp&) const {
        auto json = success();
        json["server"] = "END Editor agent server";
        json["endpoints"] = endpoints();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetState&) const {
        auto json = success();
        json["state"] = this->editorState();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapObjects& getMapObjects) const {
        auto json = success();
        json["objects"] = this->mapReader.mapObjects(getMapObjects.templateName);
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapObject& getMapObject) const {
        const auto mapObjectDetail = this->mapReader.mapObjectDetail(getMapObject.id);
        if (!mapObjectDetail) {
            return failed(404, "no_object", "no map object with that id");
        }
        auto json = success();
        json["object"] = *mapObjectDetail;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetSelection&) const {
        auto json = success();
        json["ids"] = this->mapReader.selection();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetPlayers&) const {
        auto json = success();
        json["players"] = this->mapReader.players();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetLayer&) const {
        auto json = success();
        json["layer"] = this->mapReader.layer();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapProperties&) const {
        const auto mapProperties = this->mapReader.mapProperties();
        if (!mapProperties) {
            return failed(404, "no_map", "no map is open");
        }
        auto json = success();
        json["properties"] = *mapProperties;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapSlotRules&) const {
        const auto mapSlotRules = this->mapReader.mapSlotRules();
        if (!mapSlotRules) {
            return failed(404, "no_map", "no map is open");
        }
        auto json = success();
        json["slot_rules"] = *mapSlotRules;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapStrings&) const {
        auto json = success();
        json["strings"] = this->mapReader.mapStrings();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTerrain&) const {
        const auto terrainSummary = this->terrainReader.terrainSummary();
        if (!terrainSummary) {
            return failed(404, "no_map", "no map is open");
        }
        auto json = success();
        json["terrain"] = *terrainSummary;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTerrainPoint& getTerrainPoint) const {
        if (!this->terrainReader.terrainSummary()) {
            return failed(404, "no_map", "no map is open");
        }
        const auto terrainPoint = this->terrainReader.terrainPoint(getTerrainPoint.x, getTerrainPoint.y);
        if (!terrainPoint) {
            return failed(404, "outside_map", "the point is outside the map (its border included)");
        }
        auto json = success();
        json["point"] = *terrainPoint;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapSnapshot& getMapSnapshot) const {
        const auto mapSnapshot = this->terrainReader.mapSnapshot(getMapSnapshot);
        if (!mapSnapshot) {
            return failed(404, "no_map", "no map is open");
        }
        auto json = success();
        json["snapshot"] = *mapSnapshot;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetPolygonTriggers& getPolygonTriggers) const {
        auto json = success();
        json["polygon_triggers"] = this->mapReader.polygonTriggers(getPolygonTriggers.search);
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetPolygonTrigger& getPolygonTrigger) const {
        const auto polygonTrigger = this->mapReader.polygonTrigger(getPolygonTrigger.id);
        if (!polygonTrigger) {
            return failed(404, "no_polygon_trigger", "no polygon trigger with that id");
        }
        auto json = success();
        json["polygon_trigger"] = *polygonTrigger;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetScripts& getScripts) const {
        auto json = success();
        json["scripts"] = this->scriptReader.scriptTree(getScripts.search);
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetScript& getScript) const {
        const auto scriptDetail = this->scriptReader.scriptDetail(getScript.id);
        if (!scriptDetail) {
            return failed(404, "no_script", "no script or group with that id");
        }
        auto json = success();
        json["script"] = *scriptDetail;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTriggers&) const {
        auto json = success();
        json.update(Json(this->triggerReader.triggerOverview()));
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTrigger& getTrigger) const {
        const auto triggerDetail = this->triggerReader.triggerDetail(getTrigger.name);
        if (!triggerDetail) {
            return failed(404, "no_trigger", "no trigger with that name");
        }
        auto json = success();
        json["trigger"] = *triggerDetail;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTriggerSet&) const {
        auto json = success();
        json["text"] = this->editorControl.triggerSetText();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTriggerFunctions& getTriggerFunctions) const {
        auto json = success();
        json["functions"] = this->triggerReader.triggerFunctions(getTriggerFunctions.search);
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMaps& getMaps) const {
        auto json = success();
        json["maps"] = this->catalogReader.maps(getMaps.search);
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTemplates& getTemplates) const {
        auto json = success();
        json["templates"] = this->catalogReader.templates(getTemplates.search);
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetTerrainTextures& getTerrainTextures) const {
        auto json = success();
        json["textures"] = this->catalogReader.terrainTextures(getTerrainTextures.search);
        // The open map's use of the engine's texture limits (null without a map).
        if (const auto terrainTextureUsage = this->catalogReader.terrainTextureUsage()) {
            json["usage"] = *terrainTextureUsage;
        } else {
            json["usage"] = nullptr;
        }
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetNewMapDefaults&) const {
        const auto newMapDefaults = this->catalogReader.newMapDefaults();
        if (!newMapDefaults) {
            return failed(404, "no_game", "no game is open");
        }
        auto json = success();
        json["new_map"] = *newMapDefaults;
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapCameos&) const {
        auto json = success();
        json["images"] = this->editorControl.mapCameoNames();
        return jsonReply(200, json);
    }

    Reply AgentRouter::reply(const GetMapCameo& getMapCameo) const {
        std::string error;
        const auto mapCameo = this->editorControl.mapCameo(getMapCameo.imageName, error);
        if (!mapCameo) {
            return failed(404, "no_cameo", error);
        }
        auto json = success();
        json["cameo"] = *mapCameo;
        return jsonReply(200, json);
    }
}
