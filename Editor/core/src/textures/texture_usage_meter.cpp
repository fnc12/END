#include "textures/texture_usage_meter.h"

#include "textures/texture_atlas_fit.h"
#include "textures/texture_limits.h"

#include <array>

namespace end_editor {

    namespace {
        TextureUsage usageOf(const MapTerrain& terrain,
                             const std::vector<MapTextureClass>& textureClasses,
                             std::int32_t sourceTiles) {
            const auto textureAtlasPlacement = TextureAtlasFit().place(textureClasses);
            TextureUsage textureUsage;
            textureUsage.sourceTiles = sourceTiles;
            textureUsage.textureClasses = std::int32_t(textureClasses.size());
            textureUsage.atlasSlots = textureAtlasPlacement.placedSlots;
            textureUsage.atlasArea =
                std::int64_t(textureAtlasPlacement.placedSlots) * atlasSlotPixels * atlasSlotPixels;
            textureUsage.atlasFits = textureAtlasPlacement.fits;
            textureUsage.blendTiles = std::int32_t(terrain.blendTiles.size());
            return textureUsage;
        }
    }

    TextureUsage TextureUsageMeter::measure(const MapTerrain& terrain) const {
        return usageOf(terrain, terrain.textureClasses, terrain.bitmapTileCount);
    }

    TextureUsage TextureUsageMeter::measureWith(const MapTerrain& terrain,
                                                const GlobalTextureClass& globalTextureClass) const {
        auto textureClasses = terrain.textureClasses;
        // WorldBuilder writes 0 for the legacy int of a class it adds.
        textureClasses.push_back(MapTextureClass{terrain.bitmapTileCount,
                                                 globalTextureClass.numTiles,
                                                 globalTextureClass.width,
                                                 0,
                                                 globalTextureClass.name});
        return usageOf(terrain, textureClasses, terrain.bitmapTileCount + globalTextureClass.numTiles);
    }

    std::optional<TextureLimit> TextureUsageMeter::passedLimit(const TextureUsage& textureUsage) const {
        if (textureUsage.sourceTiles > numSourceTiles) {
            return TextureLimit::sourceTiles;
        }
        if (textureUsage.textureClasses > numTextureClasses) {
            return TextureLimit::textureClasses;
        }
        if (!textureUsage.atlasFits) {
            return TextureLimit::atlasSpace;
        }
        return std::nullopt;
    }

    std::int64_t TextureUsageMeter::capacity(TextureLimit textureLimit) const {
        switch (textureLimit) {
            case TextureLimit::sourceTiles:
                return numSourceTiles;
            case TextureLimit::textureClasses:
                return numTextureClasses;
            case TextureLimit::atlasSpace:
                return std::int64_t(atlasTextureWidth) * atlasTextureWidth;
            case TextureLimit::blendTiles:
                return numBlendTiles;
        }
        return 1;
    }

    std::int64_t TextureUsageMeter::used(const TextureUsage& textureUsage, TextureLimit textureLimit) const {
        switch (textureLimit) {
            case TextureLimit::sourceTiles:
                return textureUsage.sourceTiles;
            case TextureLimit::textureClasses:
                return textureUsage.textureClasses;
            case TextureLimit::atlasSpace:
                return textureUsage.atlasArea;
            case TextureLimit::blendTiles:
                return textureUsage.blendTiles;
        }
        return 0;
    }

    TextureLimit TextureUsageMeter::closestLimit(const TextureUsage& textureUsage) const {
        constexpr std::array<TextureLimit, 4> textureLimits{
            TextureLimit::sourceTiles,
            TextureLimit::textureClasses,
            TextureLimit::atlasSpace,
            TextureLimit::blendTiles,
        };
        auto closest = textureLimits.at(0);
        for (const auto textureLimit: textureLimits) {
            // used / capacity compared without division: a * d > c * b.
            if (this->used(textureUsage, textureLimit) * this->capacity(closest) >
                this->used(textureUsage, closest) * this->capacity(textureLimit)) {
                closest = textureLimit;
            }
        }
        return closest;
    }

    std::int32_t TextureUsageMeter::percent(const TextureUsage& textureUsage, TextureLimit textureLimit) const {
        return std::int32_t(this->used(textureUsage, textureLimit) * 100 / this->capacity(textureLimit));
    }

    std::string_view TextureUsageMeter::name(TextureLimit textureLimit) const {
        switch (textureLimit) {
            case TextureLimit::sourceTiles:
                return "source_tiles";
            case TextureLimit::textureClasses:
                return "texture_classes";
            case TextureLimit::atlasSpace:
                return "atlas_space";
            case TextureLimit::blendTiles:
                return "blend_tiles";
        }
        return "";
    }
}
