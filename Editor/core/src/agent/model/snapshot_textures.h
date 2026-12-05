#pragma once

#include "agent/model/snapshot_texture_key.h"

#include <string>
#include <vector>

namespace end_editor::agent {

    // The "textures" layer of GET /map/snapshot: the same blocks as the heights, one character each, rows
    // from the south: the texture class most of the block's cells show as their base texture (a key of the
    // legend; '?' tiles of no class), and the legend of the classes the region has. Blended cells count as
    // their base texture (blends are at GET /map/terrain/at).
    struct SnapshotTextures {
        int grid = 1;
        std::vector<std::string> rows;
        std::vector<SnapshotTextureKey> legend;

        bool operator==(const SnapshotTextures&) const = default;
    };
}
