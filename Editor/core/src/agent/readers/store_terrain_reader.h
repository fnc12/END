#pragma once

#include "agent/readers/terrain_reader.h"
#include "storage.h"

namespace end_editor::agent {

    // TerrainReader over the core's store, with sqlite_orm.
    class StoreTerrainReader : public TerrainReader {
      public:
        explicit StoreTerrainReader(Storage& storage);

        std::optional<TerrainSummary> terrainSummary() const override;

        std::optional<TerrainPoint> terrainPoint(double x, double y) const override;

      private:
        Storage& storage;
    };
}
