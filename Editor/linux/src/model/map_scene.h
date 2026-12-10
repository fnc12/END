#pragma once

#include "model/map_polygon_trigger.h"
#include "storage.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace end_editor::client {

    // Everything of the open map but its models: the ground, its textures, the water, the objects, the polygon
    // triggers. Read once when the map is ready; edits replace its parts (EditorModel).
    class MapScene {
      public:
        // "<path>#<map revision>": another key is another map (or the same map opened again).
        std::string key;
        std::string name;
        int width = 0;
        int height = 0;
        int border = 0;
        // The playable area, world units: x0 y0 x1 y1.
        std::array<float, 4> playable{};
        // 18 floats: terrain ambient, diffuse, direction, then the same for objects.
        std::vector<float> lighting;
        // width * height bytes, rows south to north; a byte is 0.625 world units.
        std::vector<char> heights;
        std::optional<MapTextureRow> atlas;
        std::optional<MapTextureRow> waterTexture;
        std::int64_t atlasRevision = -1;
        std::array<float, 4> waterColor{0.5f, 0.6f, 1, 0.5f};
        float waterRepeat = 32;
        // The ground's chunks in id order (each with its revision and passability overlay).
        std::vector<MapTerrainRow> terrain;
        std::int64_t terrainRevision = -1;
        std::vector<MapWaterRow> water;
        std::vector<MapObjectRow> objects;
        std::vector<MapLinkRow> links;
        std::int64_t objectsRevision = -1;
        std::vector<MapPolygonTrigger> polygonTriggers;
        std::int64_t polygonRevision = -1;

        bool isEmpty() const;

        // The ground's height at a world position (bilinear, like the core's groundHeight).
        float groundHeight(float x, float y) const;

        // The world x/y range of the whole height map, the border included: x0 y0 x1 y1.
        std::array<float, 4> extent() const;

        // The playable area, or the whole map inside its border when the map has none.
        std::array<float, 4> playableOrWhole() const;
    };
}
