#pragma once

#include "agent/model/editor_state.h"

namespace end_editor::agent {

    // Reads the state an answer carries: the store's status, map, editor, model and play rows (the
    // router adds the pending jobs).
    class StateReader {
      public:
        virtual ~StateReader() = default;

        virtual EditorState editorState() const = 0;
    };
}
