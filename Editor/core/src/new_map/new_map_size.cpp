#include "new_map/new_map_size.h"

namespace end_editor {

    bool NewMapSize::engineAllows(std::int32_t width, std::int32_t height, std::int32_t border) const {
        if (width <= 0 || height <= 0 || border < 0) {
            return false;
        }
        const auto totalWidth = std::int64_t(width) + 2 * std::int64_t(border);
        const auto totalHeight = std::int64_t(height) + 2 * std::int64_t(border);
        if (totalWidth > maximumMapDimension || totalHeight > maximumMapDimension) {
            return false;
        }
        if (border > (totalWidth - 1) / 2 || border > (totalHeight - 1) / 2) {
            return false;
        }
        return totalWidth * totalHeight <= maximumMapArea;
    }

    std::int64_t NewMapSize::terrainBytes(std::int32_t width, std::int32_t height, std::int32_t border) const {
        const auto totalWidth = std::int64_t(width) + 2 * std::int64_t(border);
        const auto totalHeight = std::int64_t(height) + 2 * std::int64_t(border);
        const auto samples = totalWidth * totalHeight;
        return samples * (1 + 4 * 2) + totalHeight * ((totalWidth + 7) / 8);
    }

}
