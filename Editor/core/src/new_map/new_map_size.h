#pragma once

#include <cstdint>

namespace end_editor {

    // The sizes a new map may have: the engine's limits (WorldHeightMap::isValidPlayableMapSize: each side
    // with its border at most MAX_MAP_DIMENSION 8192 samples, width x height at most MAX_MAP_AREA 4096²,
    // MapReaderWriterInfo.h) and the owner's decision 7 (END-TERRAIN-EDITOR-DESIGN.md, 04/12/2026): the
    // playable width and height are at most 1024 cells each, a fixed number. It is not derived from the
    // .endmap's file size on purpose: a map may get more layers later, so the transfer limit must not set it.
    class NewMapSize {
      public:
        static constexpr std::int32_t maximumMapDimension = 8192;  // MAX_MAP_DIMENSION

        static constexpr std::int64_t maximumMapArea = std::int64_t(4096) * 4096;  // MAX_MAP_AREA

        // The largest playable width and height of a new map, in cells (decision 7); the border comes on top.
        static constexpr std::int32_t maximumPlayableSide = 1024;

        // The game sends an .endmap to the other players of a network game up to 16 MB (ConnectionManager.cpp,
        // transferFileRules). Not a rule of map.new; end-editor-cli --new-map-sizes and the tests measure a
        // new map against it.
        static constexpr std::int64_t transferLimit = std::int64_t(16) * 1024 * 1024;  // .endmap, bytes

        // What an .endmap of a new map holds besides its two terrain chunks, at most: the other chunks (the
        // sides of every playable faction, eight start waypoints, the default water, the lighting), the
        // map.str entry, the 128 x 128 preview and the SQLite file's own pages. Measured with
        // end-editor-cli --new-map-sizes (Editor/README.md, step 16).
        static constexpr std::int64_t otherBytes = 256 * 1024;

        // The engine's rule: a playable width and height of at least one cell and a border of 0 or more.
        bool engineAllows(std::int32_t width, std::int32_t height, std::int32_t border) const;

        // The bytes of HeightMapData and BlendTileData of a new map of one texture class: one byte of height
        // and four Shorts of tile indices per sample, the passability bits in rows of (width + 7) / 8 bytes.
        std::int64_t terrainBytes(std::int32_t width, std::int32_t height, std::int32_t border) const;
    };
}
