#pragma once

namespace end_editor {

    // "terrain.tool\tpassability": the Passability brush (WorldBuilder's Tile and Big Tile tools with
    // "Painting pathing info" on): a press on the ground starts a stroke, every cell under the brush gets
    // the tool's mode (passable or impassable); the release ends it (one undo step). The overlay of the stored
    // bits is shown while it is the tool.
    struct UsePassabilityTool {
        bool operator==(const UsePassabilityTool&) const = default;
    };
}
