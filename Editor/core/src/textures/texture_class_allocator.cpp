#include "textures/texture_class_allocator.h"

#include "textures/texture_atlas_fit.h"
#include "textures/texture_limits.h"

namespace end_editor {

    std::int32_t TextureClassAllocator::find(const MapTerrain& terrain, std::string_view name) const {
        for (std::size_t position = 0; position < terrain.textureClasses.size(); ++position) {
            if (terrain.textureClasses.at(position).name == name) {
                return std::int32_t(position);
            }
        }
        return -1;
    }

    std::optional<TextureLimit> TextureClassAllocator::check(const MapTerrain& terrain,
                                                             const GlobalTextureClass& globalTextureClass) const {
        if (this->find(terrain, globalTextureClass.name) >= 0) {
            return std::nullopt;
        }
        if (terrain.bitmapTileCount + globalTextureClass.numTiles > numSourceTiles) {
            return TextureLimit::sourceTiles;
        }
        if (std::int32_t(terrain.textureClasses.size()) >= numTextureClasses) {
            return TextureLimit::textureClasses;
        }
        auto textureClasses = terrain.textureClasses;
        textureClasses.push_back(MapTextureClass{terrain.bitmapTileCount,
                                                 globalTextureClass.numTiles,
                                                 globalTextureClass.width,
                                                 0,
                                                 globalTextureClass.name});
        if (!TextureAtlasFit().fits(textureClasses)) {
            return TextureLimit::atlasSpace;
        }
        return std::nullopt;
    }

    std::optional<std::int32_t> TextureClassAllocator::allocate(MapTerrain& terrain,
                                                                const GlobalTextureClass& globalTextureClass,
                                                                std::optional<TextureLimit>& textureLimit) const {
        if (const auto position = this->find(terrain, globalTextureClass.name); position >= 0) {
            return position;
        }
        textureLimit = this->check(terrain, globalTextureClass);
        if (textureLimit) {
            return std::nullopt;
        }
        // WorldBuilder writes 0 for the legacy int of a class it adds.
        terrain.textureClasses.push_back(MapTextureClass{terrain.bitmapTileCount,
                                                         globalTextureClass.numTiles,
                                                         globalTextureClass.width,
                                                         0,
                                                         globalTextureClass.name});
        terrain.bitmapTileCount += globalTextureClass.numTiles;
        return std::int32_t(terrain.textureClasses.size() - 1);
    }
}
