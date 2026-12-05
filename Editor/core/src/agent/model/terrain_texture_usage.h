#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // How much of the engine's texture limits the open map takes (map_texture_usage): GET /terrain/textures'
    // `usage`. atlasPercent: the terrain texture's area the packed classes take (with their padding), of
    // atlasAreaTotal pixels; atlasSlots: the 31 x 31 grid's slots they take; atlasFits: every class found a
    // place. sourceTiles of 1024, textureClasses of 256, blendTiles of 16192. closestLimit: the limit with the
    // largest share used ("source_tiles", "texture_classes", "atlas_space", "blend_tiles") and its percent.
    struct TerrainTextureUsage {
        int atlasPercent = 0;
        int atlasSlots = 0;
        std::int64_t atlasArea = 0;
        std::int64_t atlasAreaTotal = 0;
        bool atlasFits = true;
        int sourceTiles = 0;
        int textureClasses = 0;
        int blendTiles = 0;
        std::string closestLimit;
        int closestPercent = 0;

        bool operator==(const TerrainTextureUsage&) const = default;
    };
}
