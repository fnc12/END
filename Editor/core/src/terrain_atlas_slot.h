#pragma once

namespace end_editor {

    // Where a texture class sits in the terrain atlas, in pixels (the top left of its tiles) and its side.
    struct TerrainAtlasSlot {
        int x = 0;
        int y = 0;
        int size = 0;

        bool operator==(const TerrainAtlasSlot&) const = default;
    };
}
