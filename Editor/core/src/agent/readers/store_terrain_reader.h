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

        std::optional<MapSnapshot> mapSnapshot(const GetMapSnapshot& getMapSnapshot) const override;

      private:
        // The water areas of the store (map_polygons with the water flag, their points) as the map
        // file holds them, in file order.
        std::vector<MapPolygon> waterAreas() const;

        // The heights and passability layers over the snapshot's region.
        void gridLayers(const GetMapSnapshot& getMapSnapshot,
                        int width,
                        int height,
                        int border,
                        const std::vector<char>& heights,
                        MapSnapshot& mapSnapshot) const;

        // The texture class (the map's class row's name) of a tile index, "" none; `classRows` the map's
        // texture classes in file order.
        std::string textureClassOf(const std::vector<MapTerrainClassRow>& classRows, int tileIndex) const;

        // Without grid=: blocks of as many cells as make at most this many on the longer side.
        static constexpr int snapshotDefaultBlocks = 64;

        Storage& storage;
    };
}
