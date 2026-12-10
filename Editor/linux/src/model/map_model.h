#pragma once

#include "storage.h"

#include <vector>

namespace end_editor::client {

    // A model of the open map that finished loading (map_models) with its parts in their bind pose.
    struct MapModel {
        MapModelRow mapModelRow;
        std::vector<MapModelPartRow> parts;
    };
}
