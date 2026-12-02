#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // The user's tool, selection, clipboard and note (the map_editor row): "editor" of a state.
    struct MapEditorState {
        std::string tool;
        std::string templateName;
        std::string roadType;
        std::string team;
        double angle = 0;
        bool picker = false;
        bool pending = false;
        std::string note;
        std::string noteKind;
        std::int64_t noteSerial = 0;
        int selectionCount = 0;
        int clipboardCount = 0;

        bool operator==(const MapEditorState&) const = default;
    };
}
