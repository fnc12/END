#pragma once

#include <string>

namespace end_editor {

    // A texture class of Terrain.ini (the engine's TerrainType, TerrainTypes.cpp): what a map's
    // BlendTileData names a texture class by, and its fields. A type the file does not give a field keeps
    // DefaultTerrain's (TerrainTypeCollection::newTerrain copies it first).
    struct TerrainType {
        std::string name;  // "AsphaltType1": the engine compares it with the map's name as written
        std::string texture;  // Texture: the TGA under Art/Terrain/
        std::string terrainClass;  // Class: WorldBuilder's palette folder ("GRASS_ACCENT", "TRANSITION")
        bool blendEdges = false;  // BlendEdges: a custom blend edge texture
        // RestrictConstruction: nothing may be built over it (BuildAssistant::isLocationLegalToBuild).
        bool restrictConstruction = false;

        bool operator==(const TerrainType&) const = default;
    };
}
