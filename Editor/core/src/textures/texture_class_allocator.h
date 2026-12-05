#pragma once

#include "terrain/map_terrain.h"
#include "textures/global_texture_class.h"
#include "textures/texture_limit.h"

#include <cstdint>
#include <optional>
#include <string_view>

namespace end_editor {

    // Adds a texture class to a map's BlendTileData the way WorldBuilder does (WorldHeightMapEdit's
    // allocateTiles and canFitTexture): its tiles after the map's last ones, refused when the map would
    // pass NUM_SOURCE_TILES or NUM_TEXTURE_CLASSES, or the classes would not fit the terrain texture.
    class TextureClassAllocator {
      public:
        // getFirstTile's search: the position of the map's first texture class of that name (names are
        // compared as written, like the engine and WorldBuilder do), -1 when the map has none.
        std::int32_t find(const MapTerrain& terrain, std::string_view name) const;

        // The limit adding the class would pass; none when the map has it already or it fits.
        std::optional<TextureLimit> check(const MapTerrain& terrain,
                                          const GlobalTextureClass& globalTextureClass) const;

        // allocateTiles: the class's position in the map, added when the map has none; the limit when it
        // cannot be added (nothing changed).
        std::optional<std::int32_t> allocate(MapTerrain& terrain,
                                             const GlobalTextureClass& globalTextureClass,
                                             std::optional<TextureLimit>& textureLimit) const;
    };
}
