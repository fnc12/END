#pragma once

#include "terrain/map_terrain.h"
#include "textures/global_texture_class.h"

#include <vector>

namespace end_editor {

    // WorldBuilder's optimizeTiles: the texture classes and blend tiles made again from what the cells
    // show. The classes are added in order of first use, column by column (x outer, y inner, as
    // WorldBuilder's loops go), with the Terrain.ini size of each (the map's own for a class Terrain.ini
    // lacks); every blend tile again through findOrCreateBlendTile, so identical records are one and
    // unused ones are gone; a forced flip of a blend without a 3-way blend over it is dropped, a blend of
    // the cell's own tile and an extra blend that repeats the cell's tile or its blend are removed.
    // Unlike WorldBuilder, a cliff info keeps its tile's place in its class (WorldBuilder's remap reads a
    // stale x and y, a known bug not copied). A tile of no class is taken as the map's first class.
    class TileOptimizer {
      public:
        // False, nothing changed, when the map has no texture class or the classes made again would not
        // fit the engine's limits.
        bool optimize(MapTerrain& terrain, const std::vector<GlobalTextureClass>& globalTextureClasses) const;
    };
}
