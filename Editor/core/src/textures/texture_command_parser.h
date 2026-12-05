#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "textures/commands/texture_edit.h"

#include <array>
#include <optional>
#include <string_view>
#include <variant>

namespace end_editor {

    // Reads a texture command once, at the C ABI boundary (commands::parse hands it over): the tool, the
    // texture's name (that Terrain.ini has it is checked when it runs, like a template's), shapes and
    // points, so a malformed one is refused with its error before anything runs.
    class TextureCommandParser {
      public:
        // Whether `name` (with the command's first argument, for "terrain.tool") is one of its commands.
        bool handles(std::string_view name, const commands::CommandArguments& arguments) const;

        std::variant<TextureEdit, commands::Error> parse(std::string_view name,
                                                         const commands::CommandArguments& arguments) const;

      private:
        std::optional<TextureTool> textureToolNamed(std::string_view name) const;

        // "<x>,<y>": a ground point (world units).
        std::optional<std::array<float, 2>> parsePoint(std::string_view text) const;
    };
}
