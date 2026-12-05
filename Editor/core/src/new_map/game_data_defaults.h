#pragma once

#include "map_file.h"

#include <array>
#include <cstdint>

namespace end_editor {

    // What a new map takes from the game's GameData.ini (the engine's GlobalData, GlobalData.cpp): the
    // values the game itself starts with before a map's WorldInfo and GlobalLighting chunks replace them,
    // so a new map is written with the game's own defaults, never with another map's.
    struct GameDataDefaults {
        std::int32_t timeOfDay = 2;  // TimeOfDay: 1 morning, 2 afternoon (the engine's default), 3 evening, 4 night
        std::int32_t weather = 0;  // Weather: 0 NORMAL, 1 SNOWY
        float waterPositionZ = 0;  // WaterPositionZ: WorldBuilder's "Default Water" height
        // Use3WayTerrainBlends (an Int, GlobalData.cpp; its default 1): a blend over a blended cell goes into
        // the extra layer (WorldHeightMapEdit::blendSpecificTiles).
        bool use3WayTerrainBlends = true;
        // TerrainLighting<Time><Ambient|Diffuse|LightPos>[2|3] and TerrainObjectsLighting...: per time of day
        // (morning .. night) the three terrain lights and the three object lights. A light GameData.ini
        // does not give is black, pointing down (GlobalData's constructor).
        std::array<std::array<MapLight, 3>, 4> terrainLights{};
        std::array<std::array<MapLight, 3>, 4> objectLights{};

        bool operator==(const GameDataDefaults&) const = default;
    };
}
