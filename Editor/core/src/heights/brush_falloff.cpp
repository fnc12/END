#include "heights/brush_falloff.h"

#include "map_file.h"
#include "terrain/integer_math.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace end_editor {

    namespace {
        // 1/256 of a sample: the unit of the brush's distances.
        constexpr std::int64_t sampleUnit = 256;
        // Tool::calcRoundBlendFactor's CLOSE_ENOUGH, 0.05 of a sample.
        constexpr std::int64_t closeEnough = 13;
    }

    std::int32_t BrushFalloff::blend(BrushShape brushShape,
                                     std::int32_t centerX,
                                     std::int32_t centerY,
                                     std::int32_t x,
                                     std::int32_t y,
                                     std::int32_t width,
                                     std::int32_t feather) const {
        // An odd width centers the brush on the middle of the sample's cell (offset 0.5).
        const std::int64_t offset = (width & 1) ? sampleUnit / 2 : 0;
        const auto dx = std::llabs(std::int64_t(centerX) * sampleUnit + offset - std::int64_t(x) * sampleUnit);
        const auto dy = std::llabs(std::int64_t(centerY) * sampleUnit + offset - std::int64_t(y) * sampleUnit);
        const std::int64_t half = std::int64_t(width) * sampleUnit / 2;
        std::int64_t distance = 0;
        if (brushShape == BrushShape::round) {
            distance = integerSquareRoot(dx * dx + dy * dy);
            if (distance <= half + closeEnough) {
                return fullWeight;
            }
        } else {
            distance = std::max(dx, dy);
            if (distance <= half) {
                return fullWeight;
            }
        }
        distance -= half;
        const std::int64_t featherWidth = std::int64_t(feather) * sampleUnit;
        if (feather < 1 || distance > featherWidth) {
            return 0;
        }
        return std::int32_t((featherWidth - distance) * fullWeight / featherWidth);
    }

    void BrushFalloff::centerIndex(const MapTerrain& terrain,
                                   const PolygonPoint& polygonPoint,
                                   std::int32_t width,
                                   std::int32_t& x,
                                   std::int32_t& y) const {
        double pointX = polygonPoint.x;
        double pointY = polygonPoint.y;
        if (!(width & 1)) {
            pointX += mapXYFactor / 2;
            pointY += mapXYFactor / 2;
        }
        x = std::clamp(std::int32_t(std::floor(pointX / mapXYFactor)) + terrain.border,
                       0,
                       std::max(terrain.width - 1, 0));
        y = std::clamp(std::int32_t(std::floor(pointY / mapXYFactor)) + terrain.border,
                       0,
                       std::max(terrain.height - 1, 0));
    }
}
