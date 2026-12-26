#pragma once

#include "agent/editor_control.h"
#include "agent/readers/catalog_reader.h"
#include "agent/readers/map_reader.h"
#include "agent/readers/script_reader.h"
#include "agent/readers/state_reader.h"
#include "agent/readers/terrain_reader.h"
#include "agent/readers/trigger_reader.h"
#include "agent/refusal.h"
#include "agent/reply.h"
#include "agent/request.h"
#include "agent/route_outcome.h"

#include <chrono>
#include <optional>

namespace end_editor::agent {

    // Answers the agent server's typed requests (README "Agent server"): runs commands through the
    // editor, reads the store through the readers and turns the models into JSON (agent/json/). It
    // knows nothing of HTTP connections: it returns what to send, or what an answer waits for.
    // Any exception while answering (nlohmann's, the store's) becomes a 500 answer here, so one
    // request never stops the core's update.
    class AgentRouter {
      public:
        AgentRouter(EditorControl& editorControl,
                    StateReader& stateReader,
                    MapReader& mapReader,
                    CatalogReader& catalogReader,
                    ScriptReader& scriptReader,
                    TriggerReader& triggerReader,
                    TerrainReader& terrainReader);

        RouteOutcome route(const Request& request, std::chrono::steady_clock::time_point now);

        // The answer to a request that cannot be read.
        Reply refuse(const Refusal& refusal) const;

        // The answer of a waiting command or wait once its work is done or its time is up; none
        // while it still waits.
        std::optional<Reply> answer(const PendingAnswer& pendingAnswer, std::chrono::steady_clock::time_point now);

      private:
        RouteOutcome dispatch(const Request& request, std::chrono::steady_clock::time_point now);

        std::optional<Reply> answerWhenSettled(const PendingAnswer& pendingAnswer,
                                               std::chrono::steady_clock::time_point now);

        RouteOutcome runCommand(const RunCommand& runCommand, std::chrono::steady_clock::time_point now);

        PendingAnswer wait(const Wait& wait, std::chrono::steady_clock::time_point now) const;

        Reply reply(const GetHelp& getHelp) const;

        Reply reply(const GetState& getState) const;

        Reply reply(const GetMapObjects& getMapObjects) const;

        Reply reply(const GetMapObject& getMapObject) const;

        Reply reply(const GetSelection& getSelection) const;

        Reply reply(const GetPlayers& getPlayers) const;

        Reply reply(const GetLayer& getLayer) const;

        Reply reply(const GetMapProperties& getMapProperties) const;

        Reply reply(const GetMapSlotRules& getMapSlotRules) const;

        Reply reply(const GetMapStrings& getMapStrings) const;

        Reply reply(const GetTerrain& getTerrain) const;

        Reply reply(const GetTerrainPoint& getTerrainPoint) const;

        Reply reply(const GetMapSnapshot& getMapSnapshot) const;

        Reply reply(const GetPolygonTriggers& getPolygonTriggers) const;

        Reply reply(const GetPolygonTrigger& getPolygonTrigger) const;

        Reply reply(const GetScripts& getScripts) const;

        Reply reply(const GetScript& getScript) const;

        Reply reply(const GetTriggers& getTriggers) const;

        Reply reply(const GetTrigger& getTrigger) const;

        Reply reply(const GetTriggerSet& getTriggerSet) const;

        Reply reply(const GetTriggerFunctions& getTriggerFunctions) const;

        Reply reply(const GetMaps& getMaps) const;

        Reply reply(const GetTemplates& getTemplates) const;

        Reply reply(const GetTerrainTextures& getTerrainTextures) const;

        Reply reply(const GetNewMapDefaults& getNewMapDefaults) const;

        Reply reply(const GetMapCameos& getMapCameos) const;

        Reply reply(const GetMapCameo& getMapCameo) const;

        // The store's state with the editor's pending jobs.
        EditorState editorState() const;

        EditorControl& editorControl;

        StateReader& stateReader;

        MapReader& mapReader;

        CatalogReader& catalogReader;

        ScriptReader& scriptReader;

        TriggerReader& triggerReader;

        TerrainReader& terrainReader;
    };
}
