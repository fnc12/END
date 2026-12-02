#pragma once

#include "agent/model/editor_state.h"

#include <cstdint>
#include <optional>
#include <string>

namespace end_editor::agent {

    // The answer of a command or a wait once its work is done or its time is up: whether it is
    // done, a command's error, note, last changed object and polygon trigger, and the state.
    struct WaitAnswer {
        bool ok = true;
        bool done = false;
        std::optional<std::string> error;
        std::optional<std::string> note;
        std::optional<std::int64_t> object;
        std::optional<std::int64_t> polygonTrigger;  // the polygon trigger it made or changed last
        EditorState editorState;

        bool operator==(const WaitAnswer&) const = default;
    };
}
