#pragma once

#include "agent/readers/terrain_reader.h"
#include "map_file.h"
#include "storage.h"

#include <vector>

namespace end_editor::agent {

    // TerrainReader over the core's store, with sqlite_orm.
    class StoreTerrainReader : public TerrainReader {
      public:
        explicit StoreTerrainReader(Storage& storage);

        std::optional<TerrainSummary> terrainSummary() const override;

        std::optional<TerrainPoint> terrainPoint(double x, double y) const override;

        std::optional<MapSnapshot> mapSnapshot(const std::vector<SnapshotLayer>& snapshotLayers) const override;

      private:
        // The water areas of the store (map_polygons with the water flag, their points) as the map
        // file holds them, in file order.
        std::vector<MapPolygon> waterAreas() const;

        Storage& storage;
    };
}
