#pragma once

#include <string_view>

namespace end_editor::client {

    // The height tools (raise, lower, plateau, smooth, ramp: WorldBuilder's mound, dig, brush, feather and ramp).
    bool isHeightTool(std::string_view tool);

    // The tools of the Textures segment: paint, fill, eyedropper, blend, cliff_texture and passability.
    bool isTextureTool(std::string_view tool);
}
