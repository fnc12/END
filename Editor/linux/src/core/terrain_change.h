#pragma once

#include "storage.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor::client {

    // The ground after an edit, undo or redo: its heights and the chunks built again (with their passability
    // overlay); the terrain texture when the core made it again (every chunk is built again then).
    struct TerrainChange {
        std::vector<char> heights;
        std::vector<MapTerrainRow> chunks;
        std::int64_t revision = 0;
        std::optional<MapTextureRow> atlas;
        std::int64_t atlasRevision = -1;
    };
}
