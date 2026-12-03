#include "terrain/cliff_rule.h"

#include "map_file.h"

#include <algorithm>
#include <array>

namespace end_editor {

    namespace {
        // PATHFIND_CLIFF_SLOPE_LIMIT_F (WorldHeightMap.cpp).
        constexpr float pathfindCliffSlopeLimit = 9.8f;
    }

    std::int32_t CliffRule::rowBytes(const MapTerrain& terrain) const {
        return (terrain.width + 7) / 8;
    }

    bool CliffRule::cliffState(const MapTerrain& terrain, std::int32_t x, std::int32_t y) const {
        if (x < 0 || y < 0 || x >= terrain.width || y >= terrain.height || terrain.cellCliffState.empty()) {
            return false;
        }
        const auto byte = terrain.cellCliffState.at(std::size_t(y * this->rowBytes(terrain) + (x >> 3)));
        return (byte & (1 << (x & 7))) != 0;
    }

    void CliffRule::setCliffState(MapTerrain& terrain, std::int32_t x, std::int32_t y, bool state) const {
        if (x < 0 || y < 0 || x >= terrain.width || y >= terrain.height || terrain.cellCliffState.empty()) {
            return;
        }
        auto& byte = terrain.cellCliffState.at(std::size_t(y * this->rowBytes(terrain) + (x >> 3)));
        const auto mask = std::uint8_t(1 << (x & 7));
        if (state) {
            byte = std::uint8_t(byte | mask);
        } else {
            byte = std::uint8_t(byte & ~mask);
        }
    }

    bool CliffRule::isCliffFromHeights(const MapTerrain& terrain, std::int32_t x, std::int32_t y) const {
        // getHeight: by the linear index like the engine's, 0 outside the data.
        const auto heightAt = [&](std::int32_t sampleX, std::int32_t sampleY) {
            const auto index = std::int64_t(sampleY) * terrain.width + sampleX;
            if (index < 0 || index >= std::int64_t(terrain.heights.size())) {
                return 0.0f;
            }
            return float(terrain.heights.at(std::size_t(index))) * mapHeightScale;
        };
        const std::array<float, 4> corners{heightAt(x, y),
                                           heightAt(x + 1, y),
                                           heightAt(x, y + 1),
                                           heightAt(x + 1, y + 1)};
        const auto [lowest, highest] = std::minmax_element(corners.begin(), corners.end());
        return *highest - *lowest > pathfindCliffSlopeLimit;
    }

    void CliffRule::setCellCliffFlagFromHeights(MapTerrain& terrain, std::int32_t x, std::int32_t y) const {
        this->setCliffState(terrain, x, y, this->isCliffFromHeights(terrain, x, y));
    }

    void CliffRule::initCliffFlagsFromHeights(MapTerrain& terrain) const {
        for (std::int32_t x = 0; x < terrain.width - 1; ++x) {
            for (std::int32_t y = 0; y < terrain.height - 1; ++y) {
                this->setCellCliffFlagFromHeights(terrain, x, y);
            }
        }
    }
}
