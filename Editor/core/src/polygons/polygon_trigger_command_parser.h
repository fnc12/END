#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "polygons/commands/polygon_trigger_edit.h"

#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace end_editor {

    // Reads a polygon trigger command ("polygon.*", "placement.polygon") once, at the C ABI boundary
    // (commands::parse hands it over): ids, point indexes, numbers and point lists ("x,y;x,y;x,y")
    // checked, so a malformed one is refused with its error before anything runs.
    class PolygonTriggerCommandParser {
      public:
        // Whether `name` is one of its commands.
        bool handles(std::string_view name) const;

        // `name` is the whole command name ("polygon.create"), `arguments` what follows it (decoded).
        std::variant<PolygonTriggerEdit, commands::Error> parse(std::string_view name,
                                                                const commands::CommandArguments& arguments) const;

      private:
        std::optional<std::vector<PolygonPoint>> parsePoints(std::string_view text) const;

        std::optional<std::int32_t> parseId(std::string_view text) const;

        std::optional<int> parseIndex(std::string_view text) const;
    };
}
