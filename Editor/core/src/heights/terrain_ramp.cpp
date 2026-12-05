#include "heights/terrain_ramp.h"

#include "heights/height_shaper.h"
#include "terrain/integer_math.h"
#include "terrain/shape_distance.h"
#include "terrain/terrain_height_writer.h"

#include <algorithm>
#include <cstdlib>

namespace end_editor {

    namespace {
        constexpr std::int64_t sampleSixteenths = 160;
        constexpr std::int64_t stepSixteenths = 10;
    }

    std::int64_t TerrainRamp::groundSixteenths(const MapTerrain& terrain, float x, float y) const {
        if (terrain.heights.empty() || terrain.width < 1 || terrain.height < 1) {
            return 0;
        }
        const auto maximumX = std::int64_t(terrain.width - 1) * sampleSixteenths;
        const auto maximumY = std::int64_t(terrain.height - 1) * sampleSixteenths;
        const auto fx =
            std::clamp<std::int64_t>(sixteenths(x) + std::int64_t(terrain.border) * sampleSixteenths, 0, maximumX);
        const auto fy =
            std::clamp<std::int64_t>(sixteenths(y) + std::int64_t(terrain.border) * sampleSixteenths, 0, maximumY);
        const auto x0 = std::min<std::int64_t>(fx / sampleSixteenths, std::max(terrain.width - 2, 0));
        const auto y0 = std::min<std::int64_t>(fy / sampleSixteenths, std::max(terrain.height - 2, 0));
        const auto x1 = std::min<std::int64_t>(x0 + 1, terrain.width - 1);
        const auto y1 = std::min<std::int64_t>(y0 + 1, terrain.height - 1);
        const auto at = [&](std::int64_t i, std::int64_t j) {
            return std::int64_t(terrain.heights.at(std::size_t(j * terrain.width + i))) * stepSixteenths;
        };
        const auto tx = fx - x0 * sampleSixteenths;
        const auto ty = fy - y0 * sampleSixteenths;
        const auto south = at(x0, y0) * (sampleSixteenths - tx) + at(x1, y0) * tx;
        const auto north = at(x0, y1) * (sampleSixteenths - tx) + at(x1, y1) * tx;
        return floorDivide(south * (sampleSixteenths - ty) + north * ty, sampleSixteenths * sampleSixteenths);
    }

    std::optional<TerrainRectangle> TerrainRamp::reach(const MapTerrain& terrain,
                                                       const RampEnd& startRampEnd,
                                                       const RampEnd& endRampEnd,
                                                       float width) const {
        if (startRampEnd.x == endRampEnd.x && startRampEnd.y == endRampEnd.y) {
            return std::nullopt;
        }
        // The band's bounds: the line's, and half the width around it.
        const ShapePath shapePath{
            width,
            {PolygonPoint{startRampEnd.x, startRampEnd.y}, PolygonPoint{endRampEnd.x, endRampEnd.y}}};
        return HeightShaper().reach(terrain, shapePath, 0);
    }

    std::int64_t
    TerrainRamp::apply(MapTerrain& terrain, const RampEnd& startRampEnd, const RampEnd& endRampEnd, float width) const {
        const auto terrainRectangle = this->reach(terrain, startRampEnd, endRampEnd, width);
        if (!terrainRectangle) {
            return 0;
        }
        const HeightShaper heightShaper;
        const TerrainHeightWriter terrainHeightWriter;
        const auto startX = sixteenths(startRampEnd.x);
        const auto startY = sixteenths(startRampEnd.y);
        const auto dx = sixteenths(endRampEnd.x) - startX;
        const auto dy = sixteenths(endRampEnd.y) - startY;
        const auto lengthSquared = dx * dx + dy * dy;
        const auto length = integerSquareRoot(lengthSquared);
        const auto halfWidth = sixteenths(width) / 2;
        const auto startZ = startRampEnd.z ? sixteenths(*startRampEnd.z)
                                           : this->groundSixteenths(terrain, startRampEnd.x, startRampEnd.y);
        const auto endZ =
            endRampEnd.z ? sixteenths(*endRampEnd.z) : this->groundSixteenths(terrain, endRampEnd.x, endRampEnd.y);
        std::int64_t set = 0;
        for (auto y = terrainRectangle->y0 + 1; y < terrainRectangle->y1; ++y) {
            for (auto x = terrainRectangle->x0 + 1; x < terrainRectangle->x1; ++x) {
                const auto px = heightShaper.sampleX(terrain, x) - startX;
                const auto py = heightShaper.sampleY(terrain, y) - startY;
                const auto dot = px * dx + py * dy;
                if (dot <= 0 || dot >= lengthSquared || length == 0) {
                    continue;
                }
                const auto across = std::llabs(dx * py - dy * px) / length;
                if (across >= halfWidth) {
                    continue;
                }
                const auto height = startZ + floorDivide(dot * (endZ - startZ), lengthSquared);
                terrainHeightWriter.setHeight(terrain,
                                              x,
                                              y,
                                              std::uint8_t(std::clamp<std::int64_t>(height / stepSixteenths, 0, 255)));
                ++set;
            }
        }
        return set;
    }
}
