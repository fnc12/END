#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "heights/commands/height_edit.h"

#include <optional>
#include <string_view>
#include <variant>

namespace end_editor {

    // Reads a height command once, at the C ABI boundary (commands::parse hands it over): the tool and its
    // settings within WorldBuilder's ranges, heights within the height map's (0 to 255 steps of 0.625,
    // 159.375 world units), shapes and points checked, so a malformed one is refused with its error
    // before anything runs.
    class HeightCommandParser {
      public:
        // Whether `name` (with the command's first argument, for "terrain.tool") is one of its commands.
        bool handles(std::string_view name, const commands::CommandArguments& arguments) const;

        std::variant<HeightEdit, commands::Error> parse(std::string_view name,
                                                        const commands::CommandArguments& arguments) const;

      private:
        std::optional<float> parseHeight(std::string_view text) const;

        std::optional<RampEnd> parseRampEnd(std::string_view text) const;
    };
}
