#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "water/commands/water_edit.h"

#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace end_editor {

    // Reads a water command ("water.*", "terrain.tool") once, at the C ABI boundary (commands::parse
    // hands it over): heights within the height map's range (0 to 255 steps of 0.625, 159.375 world
    // units), points and outlines ("polygon:x,y;x,y;x,y", "rect:x0,y0,x1,y1") checked, so a malformed
    // one is refused with its error before anything runs.
    class WaterCommandParser {
      public:
        // Whether `name` is one of its commands.
        bool handles(std::string_view name) const;

        // `name` is the whole command name ("water.area"), `arguments` what follows it (decoded).
        std::variant<WaterEdit, commands::Error> parse(std::string_view name,
                                                       const commands::CommandArguments& arguments) const;

      private:
        std::optional<float> parseHeight(std::string_view text) const;

        std::optional<PolygonPoint> parsePoint(std::string_view text) const;

        std::optional<std::vector<PolygonPoint>> parseOutline(std::string_view text) const;
    };
}
