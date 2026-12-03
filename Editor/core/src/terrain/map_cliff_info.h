#pragma once

#include <array>
#include <cstdint>

namespace end_editor {

    // Texture coordinates of a cliff cell, stretched so steep slopes do not smear (the engine's
    // TCliffInfo, WorldHeightMap.h). In units of the 2048-pixel atlas WorldBuilder had, relative to the
    // class's bottom left.
    struct MapCliffInfo {
        std::int32_t tile = 0;  // tileIndex (a Short in the engine, an Int in the file)
        std::array<float, 8> uv{};  // u0 v0 u1 v1 u2 v2 u3 v3
        std::uint8_t flip = 0;
        std::uint8_t mutant = 0;

        bool operator==(const MapCliffInfo&) const = default;
    };
}
