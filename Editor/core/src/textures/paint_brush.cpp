#include "textures/paint_brush.h"

#include "terrain/integer_math.h"

#include <cstdlib>

namespace end_editor {

    namespace {
        // 1/256 of a cell; CLOSE_ENOUGH of calcRoundBlendFactor, 0.05 of it.
        constexpr std::int64_t cellUnit = 256;
        constexpr std::int64_t closeEnough = 13;
    }

    void PaintBrush::forEachCell(const MapTerrain& terrain,
                                 BrushShape brushShape,
                                 std::int32_t width,
                                 std::int32_t centerX,
                                 std::int32_t centerY,
                                 const std::function<void(std::int32_t, std::int32_t)>& visit) const {
        const auto minX = centerX - width / 2;
        const auto minY = centerY - width / 2;
        // The brush's middle, in 1/256 cell: the middle of the center cell for an odd width, its corner
        // for an even one.
        const std::int64_t middleX = std::int64_t(centerX) * cellUnit + ((width & 1) ? cellUnit / 2 : 0);
        const std::int64_t middleY = std::int64_t(centerY) * cellUnit + ((width & 1) ? cellUnit / 2 : 0);
        const std::int64_t half = std::int64_t(width) * cellUnit / 2;
        for (auto i = minX; i < minX + width; ++i) {
            if (i < 0 || i >= terrain.width) {
                continue;
            }
            for (auto j = minY; j < minY + width; ++j) {
                if (j < 0 || j >= terrain.height) {
                    continue;
                }
                if (brushShape == BrushShape::round) {
                    const auto dx = std::llabs(std::int64_t(i) * cellUnit + cellUnit / 2 - middleX);
                    const auto dy = std::llabs(std::int64_t(j) * cellUnit + cellUnit / 2 - middleY);
                    if (integerSquareRoot(dx * dx + dy * dy) > half + closeEnough) {
                        continue;
                    }
                }
                visit(i, j);
            }
        }
    }
}
