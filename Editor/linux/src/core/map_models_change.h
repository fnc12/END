#pragma once

#include "model/map_model.h"
#include "storage.h"

#include <vector>

namespace end_editor::client {

    // The map's models that finished loading since the read before, with the textures new to the client.
    struct MapModelsChange {
        int modelCount = 0;
        int modelsLoaded = 0;
        std::vector<MapModelTextureRow> textures;
        std::vector<MapModel> models;
    };
}
