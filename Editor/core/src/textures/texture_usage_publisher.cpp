#include "textures/texture_usage_publisher.h"

#include "textures/texture_class_allocator.h"
#include "textures/texture_limits.h"
#include "textures/texture_usage_meter.h"

#include <string>

namespace end_editor {

    void TextureUsagePublisher::publish(Storage& storage,
                                        const MapTerrain& terrain,
                                        const TexturePalette& texturePalette,
                                        std::int64_t revision) const {
        const TextureUsageMeter textureUsageMeter;
        const auto textureUsage = textureUsageMeter.measure(terrain);
        MapTextureUsageRow mapTextureUsageRow;
        mapTextureUsageRow.sourceTiles = textureUsage.sourceTiles;
        mapTextureUsageRow.textureClasses = textureUsage.textureClasses;
        mapTextureUsageRow.atlasSlots = textureUsage.atlasSlots;
        mapTextureUsageRow.atlasArea = textureUsage.atlasArea;
        mapTextureUsageRow.atlasAreaTotal = textureUsageMeter.capacity(TextureLimit::atlasSpace);
        mapTextureUsageRow.atlasPercent = textureUsageMeter.percent(textureUsage, TextureLimit::atlasSpace);
        mapTextureUsageRow.atlasFits = textureUsage.atlasFits;
        mapTextureUsageRow.blendTiles = textureUsage.blendTiles;
        const auto closestLimit = textureUsageMeter.closestLimit(textureUsage);
        mapTextureUsageRow.closestLimit = std::string(textureUsageMeter.name(closestLimit));
        mapTextureUsageRow.closestPercent = textureUsageMeter.percent(textureUsage, closestLimit);
        mapTextureUsageRow.closestNote = this->closestNote(textureUsage);
        mapTextureUsageRow.revision = revision;

        storage.remove_all<MapTextureRefusalRow>();
        const TextureClassAllocator textureClassAllocator;
        for (const auto& globalTextureClass: texturePalette.globalTextureClasses) {
            if (const auto textureLimit = textureClassAllocator.check(terrain, globalTextureClass)) {
                storage.insert(MapTextureRefusalRow{0,
                                                    globalTextureClass.name,
                                                    std::string(textureUsageMeter.name(*textureLimit)),
                                                    this->refusalNote(*textureLimit, terrain, globalTextureClass)});
            }
        }
        storage.replace(mapTextureUsageRow);
    }

    void TextureUsagePublisher::clear(Storage& storage) const {
        storage.remove_all<MapTextureRefusalRow>();
        storage.remove_all<MapTextureUsageRow>();
    }

    std::string TextureUsagePublisher::refusalNote(TextureLimit textureLimit,
                                                   const MapTerrain& terrain,
                                                   const GlobalTextureClass& globalTextureClass) const {
        const std::string replace = " Fill with replace can put it in place of one of the map's textures.";
        switch (textureLimit) {
            case TextureLimit::sourceTiles:
                return "Doesn't fit: its " + std::to_string(globalTextureClass.numTiles) +
                       " tiles would take the map past the engine's " + std::to_string(numSourceTiles) +
                       " texture tiles (it has " + std::to_string(terrain.bitmapTileCount) + ")." + replace;
            case TextureLimit::textureClasses:
                return "Doesn't fit: the map already has " + std::to_string(terrain.textureClasses.size()) +
                       " textures, the engine's most." + replace;
            case TextureLimit::atlasSpace:
                return "Doesn't fit: the map's terrain texture has no free place for its " +
                       std::to_string(globalTextureClass.width) + " x " + std::to_string(globalTextureClass.width) +
                       " tiles." + replace;
            case TextureLimit::blendTiles:
                break;
        }
        return "Doesn't fit: a limit of the engine." + replace;
    }

    std::string TextureUsagePublisher::closestNote(const TextureUsage& textureUsage) const {
        const TextureUsageMeter textureUsageMeter;
        const auto closestLimit = textureUsageMeter.closestLimit(textureUsage);
        const auto percent = std::to_string(textureUsageMeter.percent(textureUsage, closestLimit)) + "%";
        const auto counted = std::to_string(textureUsageMeter.used(textureUsage, closestLimit)) + " of " +
                             std::to_string(textureUsageMeter.capacity(closestLimit));
        switch (closestLimit) {
            case TextureLimit::atlasSpace:
                return "";
            case TextureLimit::sourceTiles:
                return "Nearer now: the texture tiles, " + counted + " (" + percent +
                       "). A texture whose tiles would pass it is refused.";
            case TextureLimit::textureClasses:
                return "Nearer now: the number of textures, " + counted + " (" + percent +
                       "). A new texture past it is refused.";
            case TextureLimit::blendTiles:
                return "Nearer now: the blend tiles (the soft edges between textures), " + counted + " (" + percent +
                       "). A stroke that would need more is refused.";
        }
        return "";
    }
}
