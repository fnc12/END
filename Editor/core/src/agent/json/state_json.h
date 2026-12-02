#pragma once

#include "agent/json/json.h"
#include "agent/model/editor_state.h"
#include "agent/model/map_editor_state.h"
#include "agent/model/map_state.h"
#include "agent/model/model_state.h"
#include "agent/model/play_state.h"
#include "agent/model/status_state.h"

// The state an answer carries (README "Agent server"), nlohmann's to_json / from_json (found by
// argument-dependent lookup: assign a model to a Json, or get<T>() it back).
namespace end_editor::agent {

    void to_json(Json& json, const StatusState& statusState);

    void from_json(const Json& json, StatusState& statusState);

    void to_json(Json& json, const MapState& mapState);

    void from_json(const Json& json, MapState& mapState);

    void to_json(Json& json, const MapEditorState& mapEditorState);

    void from_json(const Json& json, MapEditorState& mapEditorState);

    void to_json(Json& json, const ModelState& modelState);

    void from_json(const Json& json, ModelState& modelState);

    void to_json(Json& json, const PlayState& playState);

    void from_json(const Json& json, PlayState& playState);

    // "status", "map", "editor", "model", "play" (each when the store has it), "pending_jobs".
    void to_json(Json& json, const EditorState& editorState);

    void from_json(const Json& json, EditorState& editorState);
}
