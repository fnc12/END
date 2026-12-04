#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // "map.new\t<name>\t<width>\t<height>\t<border>\t<base height>\t<texture>\t<start positions>[\treplace]":
    // a new map (END-TERRAIN-EDITOR-DESIGN.md 1.9), written as <user Maps>/<name>/<name>.endmap and
    // opened. Width and height are the playable area in cells, the border the cells around it on each
    // side (WorldBuilder's New dialog: the height map has width + 2 border samples per row); the base
    // height is in world units (0..159.375, rounded to the height map's 0.625 steps); the texture a
    // Terrain.ini type; 2..8 start positions placed on a ring. "replace": an existing map of that name
    // is written over.
    struct NewMap {
        std::string name;
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::int32_t border = 0;
        float baseHeight = 0;
        std::string texture;
        std::int32_t startPositions = 2;
        bool replace = false;

        bool operator==(const NewMap&) const = default;
    };
}
