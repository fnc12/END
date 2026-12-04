#pragma once

#include <cstdint>

namespace end_editor {

    // The sizes a new map may have, the owner's decision 7 (END-TERRAIN-EDITOR-DESIGN.md): the whole map, the
    // playable width and height with the border on both sides (the height map's samples per side, width + 2 x
    // border), is at most 1024 x 1024. A fixed number, not derived from the .endmap's file size: a map may get
    // more layers later. Far inside the engine's own limits (WorldHeightMap::isValidPlayableMapSize: 8192 per
    // side, 4096² in all).
    class NewMapSize {
      public:
        static constexpr std::int32_t maximumMapSide = 1024;

        // The game sends an .endmap to the other players up to 16 MB (ConnectionManager.cpp, transferFileRules).
        // Not a rule of map.new: the largest new map stays well under it (tests, end-editor-cli --new-map-sizes).
        static constexpr std::int64_t transferLimit = std::int64_t(16) * 1024 * 1024;  // .endmap, bytes

        // What an .endmap of a new map holds besides its two terrain chunks, at most: the other chunks, the
        // map.str entry, the preview and the SQLite file's own pages (measured with --new-map-sizes).
        static constexpr std::int64_t otherBytes = 256 * 1024;

        // Width and height of at least one cell, a border of 0 or more, the whole map at most maximumMapSide.
        bool fits(std::int32_t width, std::int32_t height, std::int32_t border) const;

        // The largest playable width and height with this border (0 when the border leaves no room).
        std::int32_t largestPlayableSide(std::int32_t border) const;

        // The bytes of HeightMapData and BlendTileData of a new map of one texture class: one byte of height
        // and four Shorts of tile indices per sample, the passability bits in rows of (width + 7) / 8 bytes.
        std::int64_t terrainBytes(std::int32_t width, std::int32_t height, std::int32_t border) const;
    };
}
