#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // The open map's row without its blobs (heights, lighting): "map" of an answer's state.
    struct MapState {
        std::string path;
        std::string name;
        std::string state;
        std::string message;
        double progress = 0;
        int width = 0;
        int height = 0;
        int objectCount = 0;
        int modelCount = 0;
        int modelsLoaded = 0;
        std::int64_t objectRevision = 0;
        int undoCount = 0;
        int redoCount = 0;
        bool edited = false;
        std::int64_t lastObject = 0;
        std::string editMessage;
        std::string savedPath;
        std::string saveConflict;
        std::int64_t polygonRevision = 0;
        int polygonCount = 0;
        std::int64_t lastPolygon = 0;

        bool operator==(const MapState&) const = default;
    };
}
