#pragma once

#include "terrain_atlas_slot.h"

#include <vector>

namespace end_editor {

    // How the open map's terrain atlas is laid out (buildMapScene): the slot of each texture class, then
    // the placeholder's for tiles of no class, the class of each source tile (-1 none) and the atlas's
    // size. What TerrainChunkBuilder needs to build a chunk again after an edit.
    struct TerrainAtlasLayout {
        std::vector<TerrainAtlasSlot> slots;
        std::vector<int> tileClass;
        int atlasWidth = 0;
        int atlasHeight = 0;

        bool operator==(const TerrainAtlasLayout&) const = default;
    };
}
