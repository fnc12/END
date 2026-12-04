#include "new_map/start_position_ring.h"

#include <cmath>

namespace end_editor {

    PolygonPoint StartPositionRing::position(int start, int count, const std::array<float, 4>& playable) const {
        constexpr double pi = 3.14159265358979323846;
        constexpr double share = 0.35;
        const double middleX = (double(playable.at(0)) + double(playable.at(2))) / 2;
        const double middleY = (double(playable.at(1)) + double(playable.at(3))) / 2;
        const double radiusX = share * (double(playable.at(2)) - double(playable.at(0)));
        const double radiusY = share * (double(playable.at(3)) - double(playable.at(1)));
        const double degrees = 225.0 - 360.0 * double(start - 1) / double(count > 0 ? count : 1);
        const double angle = degrees * pi / 180.0;
        return PolygonPoint{float(std::floor(middleX + radiusX * std::cos(angle) + 0.5)),
                            float(std::floor(middleY + radiusY * std::sin(angle) + 0.5))};
    }
}
