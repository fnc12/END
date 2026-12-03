#pragma once

#include "agent/model/terrain_boundary.h"
#include "agent/model/terrain_passability.h"
#include "agent/model/terrain_texture_class.h"

#include <vector>

namespace end_editor::agent {

    // The open map's terrain model (map row, map_terrain_data, map_terrain_classes,
    // map_terrain_boundaries): GET /map/terrain. Sizes in samples (border included) and cells, heights
    // in world units.
    struct TerrainSummary {
        int heightMapVersion = 0;
        int blendTileVersion = 0;
        int width = 0;
        int height = 0;
        int border = 0;
        std::vector<TerrainBoundary> boundaries;
        double lowestHeight = 0;
        double highestHeight = 0;
        int bitmapTileCount = 0;
        int blendTileCount = 0;
        int cliffInfoCount = 0;
        int edgeTileCount = 0;
        int repairedIndices = 0;
        std::vector<TerrainTextureClass> textureClasses;
        std::vector<TerrainTextureClass> edgeTextureClasses;
        TerrainPassability terrainPassability;

        bool operator==(const TerrainSummary&) const = default;
    };
}
