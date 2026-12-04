#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // new_map (one row, id 1): what the New Map sheet starts with and offers, written at game.open.
    // WorldBuilder's New dialog defaults (100 x 100 cells, border 30, height 16 steps = 10 world units), the
    // texture WorldBuilder would paint with (the first Terrain.ini type it could load), 2 start positions;
    // the Default Water's height (GameData's WaterPositionZ, whole units); how many sides a new map gets
    // (neutral, PlyrCivilian, one Skirmish<Faction> per playable faction); the largest playable side of a new map
    // (NewMapSize::maximumPlayableSide, 1024) and the size presets up to it (comma separated playable sides);
    // the .endmap transfer limit, for information.
    struct NewMapRow {
        std::int64_t id = 1;
        std::int32_t width = 100;
        std::int32_t height = 100;
        std::int32_t border = 30;
        double baseHeight = 10;
        std::string texture;
        std::int32_t startPositions = 2;
        std::int32_t waterHeight = 0;
        std::int32_t sides = 0;
        std::int32_t largestSide = 0;
        std::string sizePresets;
        std::int64_t transferLimit = 0;
    };
}
