#pragma once

#include "terrain_atlas_layout.h"
#include "end_model/texture.h"

#include <array>
#include <string>
#include <vector>

namespace end_editor {

    // The terrain texture of a map (TerrainAtlasBuilder): the image, where each texture class is in it,
    // the average color of each source tile by tile number (black for tiles of no class), and what could
    // not be read.
    struct TerrainAtlas {
        end_model::Image atlas;
        TerrainAtlasLayout atlasLayout;
        std::vector<std::array<float, 3>> tileColors;
        std::vector<std::string> warnings;
    };
}
