#pragma once

#include "storage.h"
#include "terrain/map_terrain.h"

namespace end_editor {

    // Writes the open map's terrain model to the store (map_terrain_data, map_terrain_classes,
    // map_terrain_boundaries) for the readers of the agent server; the heights are the map row's.
    class TerrainPublisher {
      public:
        void publish(Storage& storage, const MapTerrain& terrain) const;

        // No map: the tables empty.
        void clear(Storage& storage) const;
    };
}
