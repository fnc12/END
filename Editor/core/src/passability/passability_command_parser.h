#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "passability/commands/passability_edit.h"

#include <optional>
#include <string_view>
#include <variant>

namespace end_editor {

    // Reads a passability command once, at the C ABI boundary (commands::parse hands it over): the tool, the
    // brush's mode, the overlay, and the shape command's shape and mode, so a malformed one is refused with its
    // error before anything runs.
    class PassabilityCommandParser {
      public:
        // Whether `name` (with the command's first argument, for "terrain.tool") is one of its commands.
        bool handles(std::string_view name, const commands::CommandArguments& arguments) const;

        std::variant<PassabilityEdit, commands::Error> parse(std::string_view name,
                                                             const commands::CommandArguments& arguments) const;

      private:
        // "passable" | "impassable" | "auto" (when `automatic` is allowed).
        std::optional<PassabilityMode> modeNamed(std::string_view name, bool automatic) const;
    };
}
