#pragma once

#include <cstdint>

namespace end_editor {

    // Where updateTileTexturePositions' packing ends (TextureAtlasFit::place): whether every class found a
    // place, and how many slots of the atlas grid the classes that found one take (a class of w x w tiles
    // takes w * w slots, each a tile with its padding).
    struct TextureAtlasPlacement {
        bool fits = true;
        std::int32_t placedSlots = 0;

        bool operator==(const TextureAtlasPlacement&) const = default;
    };
}
