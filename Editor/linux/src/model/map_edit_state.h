#pragma once

#include <cstdint>
#include <string>

namespace end_editor::client {

    // The map row's editing columns: what an edit, undo, redo or save changed (storage.h MapRow).
    struct MapEditState {
        std::int64_t objectRevision = -1;
        int undoCount = 0;
        int redoCount = 0;
        bool edited = false;
        std::int64_t lastObject = 0;
        std::string editMessage;
        std::string savedPath;
        std::string saveConflict;
        std::int64_t polygonRevision = -1;
        std::int64_t terrainRevision = -1;
        std::int64_t atlasRevision = -1;
        std::int64_t triggerRevision = -1;
        int triggerErrors = 0;
        std::int64_t propertiesRevision = -1;
        // The name Save As offers (the core's map.save_name: "<name> (my edit)" for an official map).
        std::string saveName;

        bool operator==(const MapEditState&) const = default;
    };
}
