#include "model/map_polygon_trigger.h"

namespace end_editor::client {

    std::array<float, 2> MapPolygonTrigger::center() const {
        return {float(this->mapPolygonRow.x0 + this->mapPolygonRow.x1) / 2,
                float(this->mapPolygonRow.y0 + this->mapPolygonRow.y1) / 2};
    }
}
