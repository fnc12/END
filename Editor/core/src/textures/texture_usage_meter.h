#pragma once

#include "terrain/map_terrain.h"
#include "textures/global_texture_class.h"
#include "textures/texture_limit.h"
#include "textures/texture_usage.h"

#include <cstdint>
#include <optional>
#include <string_view>

namespace end_editor {

    // Measures a map's use of the engine's texture limits, the one place the limits are compared: the
    // refusal of a new texture (TextureClassAllocator::check) and what the palette shows (how full the map
    // is, which texture would not fit) both come from here.
    class TextureUsageMeter {
      public:
        // The map as it is.
        TextureUsage measure(const MapTerrain& terrain) const;

        // The map with that class added after its last one, as allocateTiles adds it.
        TextureUsage measureWith(const MapTerrain& terrain, const GlobalTextureClass& globalTextureClass) const;

        // The first limit a class add would pass (NUM_SOURCE_TILES, NUM_TEXTURE_CLASSES, the terrain texture,
        // in canFitTexture's order); none when it fits. The blend tiles are checked as the blends are made.
        std::optional<TextureLimit> passedLimit(const TextureUsage& textureUsage) const;

        // What a limit holds (pixels for the terrain texture) and how much of it the map uses.
        std::int64_t capacity(TextureLimit textureLimit) const;

        std::int64_t used(const TextureUsage& textureUsage, TextureLimit textureLimit) const;

        // The limit the map is nearest to: the largest share used (the first in TextureLimit's order on a tie).
        TextureLimit closestLimit(const TextureUsage& textureUsage) const;

        // used * 100 / capacity, rounded down.
        std::int32_t percent(const TextureUsage& textureUsage, TextureLimit textureLimit) const;

        // The limit's name in the store and the agent server: "source_tiles", "texture_classes",
        // "atlas_space", "blend_tiles".
        std::string_view name(TextureLimit textureLimit) const;
    };
}
