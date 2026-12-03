#pragma once

#include <cstdint>

namespace end_editor {

    // A playable area of HeightMapData (version 4, the engine's m_boundaries): its size in cells,
    // counted from the border's corner. The game plays in boundary 0 (W3DTerrainLogic, m_activeBoundary).
    struct TerrainBoundary {
        std::int32_t x = 0;
        std::int32_t y = 0;

        bool operator==(const TerrainBoundary&) const = default;
    };
}
