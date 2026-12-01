#pragma once

// map_chunks, one row (id 1): the map's EA DataChunk stream as one blob, exactly the bytes a .map
// file would have (terrain, objects, polygon triggers, waypoints, sides, teams, EA scripts, world
// info, lighting, MapPreview), so every engine parser and the editor's writer are reused unchanged.

#include <cstdint>
#include <vector>

namespace end_map {

    struct MapChunksRow {
        std::int64_t id = 1;

        std::vector<char> bytes;

        bool operator==(const MapChunksRow&) const = default;
    };
}
