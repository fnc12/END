#pragma once

#include "agent/model/map_editor_state.h"
#include "agent/model/map_state.h"
#include "agent/model/model_state.h"
#include "agent/model/play_state.h"
#include "agent/model/status_state.h"

#include <cstdint>
#include <optional>

namespace end_editor::agent {

    // The state an answer carries (GET /state, the answers of commands and waits): each part only
    // when the store has its row, and how many jobs are queued.
    struct EditorState {
        std::optional<StatusState> statusState;
        std::optional<MapState> mapState;
        std::optional<MapEditorState> mapEditorState;
        std::optional<ModelState> modelState;
        std::optional<PlayState> playState;
        std::int64_t pendingJobs = 0;

        bool operator==(const EditorState&) const = default;
    };
}
