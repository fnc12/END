#pragma once

#include "textures/texture_tool.h"

namespace end_editor {

    // "terrain.tool\t<paint|fill|eyedropper|blend|cliff_texture>": a texture tool. Paint: a press on the
    // ground starts a stroke (the brush paints where the mouse goes, the edges blended at the release; one
    // undo step); fill, eyedropper, blend and cliff_texture work where the mouse is pressed.
    struct UseTextureTool {
        TextureTool textureTool = TextureTool::paint;

        bool operator==(const UseTextureTool&) const = default;
    };
}
