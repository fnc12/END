#include "textures/texture_usage_publisher.h"

#include "textures/texture_class_allocator.h"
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
        mapTextureUsageRow.revision = revision;

        storage.remove_all<MapTextureRefusalRow>();
        const TextureClassAllocator textureClassAllocator;
        for (const auto& globalTextureClass: texturePalette.globalTextureClasses) {
            if (const auto textureLimit = textureClassAllocator.check(terrain, globalTextureClass)) {
                storage.insert(MapTextureRefusalRow{0,
                                                    globalTextureClass.name,
                                                    std::string(textureUsageMeter.name(*textureLimit))});
            }
        }
        storage.replace(mapTextureUsageRow);
    }

    void TextureUsagePublisher::clear(Storage& storage) const {
        storage.remove_all<MapTextureRefusalRow>();
        storage.remove_all<MapTextureUsageRow>();
    }
}
