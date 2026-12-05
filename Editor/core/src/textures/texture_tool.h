#pragma once

namespace end_editor {

    // The texture tools ("terrain.tool\t<paint|fill|eyedropper|blend>"), WorldBuilder's: paint is the Tile
    // and BigTile tools (then autoBlendOut), fill the FloodFillTool, eyedropper the EyedropperTool, blend
    // the AutoEdgeOutTool.
    enum class TextureTool {
        paint,
        fill,
        eyedropper,
        blend,
    };
}
