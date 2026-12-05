#pragma once

#include "storage.h"
#include "terrain/map_terrain.h"
#include "textures/texture_palette.h"

#include <cstdint>

namespace end_editor {

    // Writes how much of the engine's texture limits the open map takes (map_texture_usage) and which of the
    // palette's textures it could not take now (map_texture_refusals), for the palette of both clients and
    // the agent server's GET /terrain/textures.
    class TextureUsagePublisher {
      public:
        void publish(Storage& storage,
                     const MapTerrain& terrain,
                     const TexturePalette& texturePalette,
                     std::int64_t revision) const;

        // No map: the tables empty.
        void clear(Storage& storage) const;
    };
}
