#include "new_map/new_map_size.h"

namespace end_editor {

    bool NewMapSize::fits(std::int32_t width, std::int32_t height, std::int32_t border) const {
        return width >= 1 && height >= 1 && border >= 0 && width <= this->largestPlayableSide(border) &&
               height <= this->largestPlayableSide(border);
    }

    std::int32_t NewMapSize::largestPlayableSide(std::int32_t border) const {
        const auto side = std::int64_t(maximumMapSide) - 2 * std::int64_t(border);
        if (side < 0) {
            return 0;
        }
        return std::int32_t(side);
    }

    std::int64_t NewMapSize::terrainBytes(std::int32_t width, std::int32_t height, std::int32_t border) const {
        const auto totalWidth = std::int64_t(width) + 2 * std::int64_t(border);
        const auto totalHeight = std::int64_t(height) + 2 * std::int64_t(border);
        const auto samples = totalWidth * totalHeight;
        return samples * (1 + 4 * 2) + totalHeight * ((totalWidth + 7) / 8);
    }

}
