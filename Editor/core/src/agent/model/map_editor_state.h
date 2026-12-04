#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace end_editor::agent {

    // The user's tool, selection, clipboard, note and polygon triggers (the map_editor row): "editor" of a state.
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
        bool polygonsShown = false;  // the layer (polygon.show)
        bool polygonsVisible = false;  // drawn: the layer or the polygon tool
        std::optional<std::int64_t> polygon;  // the selected polygon trigger's id
        int polygonPoint = -1;
        int draftCount = 0;

        bool operator==(const MapEditorState&) const = default;
    };
}
