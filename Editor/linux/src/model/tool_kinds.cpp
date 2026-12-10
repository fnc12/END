#include "model/tool_kinds.h"

#include <array>

namespace end_editor::client {

    bool isHeightTool(std::string_view tool) {
        constexpr std::array<std::string_view, 5> tools = {"raise", "lower", "plateau", "smooth", "ramp"};
        for (const auto name: tools) {
            if (name == tool) {
                return true;
            }
        }
        return false;
    }

    bool isTextureTool(std::string_view tool) {
        constexpr std::array<std::string_view, 6> tools =
            {"paint", "fill", "eyedropper", "blend", "cliff_texture", "passability"};
        for (const auto name: tools) {
            if (name == tool) {
                return true;
            }
        }
        return false;
    }
}
