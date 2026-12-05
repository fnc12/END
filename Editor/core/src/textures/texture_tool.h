#pragma once

namespace end_editor {

    // The texture tools ("terrain.tool\t<paint|fill|eyedropper|blend|cliff_texture>"), WorldBuilder's: paint
    // is the Tile and BigTile tools (then autoBlendOut), fill the FloodFillTool, eyedropper the
    // EyedropperTool, blend the AutoEdgeOutTool, cliff_texture the FloodFillTool's cliff mode
    // (doCliffAdjustment).
    enum class TextureTool {
        paint,
        fill,
        eyedropper,
        blend,
        cliffTexture,
    };
}
