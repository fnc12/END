#include "terrain/terrain_height_writer.h"

#include "terrain/cliff_rule.h"

namespace end_editor {

    void
    TerrainHeightWriter::setHeight(MapTerrain& terrain, std::int32_t x, std::int32_t y, std::uint8_t height) const {
        if (x < 0 || y < 0 || x >= terrain.width || y >= terrain.height) {
            return;
        }
        terrain.heights.at(std::size_t(y) * std::size_t(terrain.width) + std::size_t(x)) = height;
        const CliffRule cliffRule;
        cliffRule.setCellCliffFlagFromHeights(terrain, x, y);
        cliffRule.setCellCliffFlagFromHeights(terrain, x - 1, y);
        cliffRule.setCellCliffFlagFromHeights(terrain, x, y - 1);
        cliffRule.setCellCliffFlagFromHeights(terrain, x - 1, y - 1);
    }

    std::uint8_t TerrainHeightWriter::height(const MapTerrain& terrain, std::int32_t x, std::int32_t y) const {
        if (x < 0 || y < 0 || x >= terrain.width || y >= terrain.height) {
            return 0;
        }
        return terrain.heights.at(std::size_t(y) * std::size_t(terrain.width) + std::size_t(x));
    }
}
