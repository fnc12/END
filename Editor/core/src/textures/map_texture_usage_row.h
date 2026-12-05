#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_texture_usage (one row, id 1; none without a map): how much of the engine's texture limits the open
    // map takes (TextureUsageMeter). source_tiles of 1024 (NUM_SOURCE_TILES), texture_classes of 256
    // (NUM_TEXTURE_CLASSES), blend_tiles of 16192 (NUM_BLEND_TILES, slot 0 included); the terrain texture:
    // atlas_slots of the 31 x 31 grid, atlas_area of atlas_area_total pixels (the placed classes with their
    // padding over the whole texture), atlas_percent = atlas_area * 100 / atlas_area_total, atlas_fits whether
    // every class found a place. closest_limit: the limit with the largest share used ("source_tiles",
    // "texture_classes", "atlas_space", "blend_tiles"), closest_percent its share; closest_note, in plain words,
    // when that limit is another than the terrain texture ("" else: the palette's line shows only the
    // texture's share, the note goes into its "?"). revision grows with each
    // write (with map_texture_refusals).
    struct MapTextureUsageRow {
        int id = 1;
        int sourceTiles = 0;
        int textureClasses = 0;
        int atlasSlots = 0;
        std::int64_t atlasArea = 0;
        std::int64_t atlasAreaTotal = 0;
        int atlasPercent = 0;
        bool atlasFits = true;
        int blendTiles = 0;
        std::string closestLimit;
        int closestPercent = 0;
        std::string closestNote;
        std::int64_t revision = 0;
    };
}
