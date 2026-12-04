#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "new_map/commands/new_map.h"
#include "new_map/commands/start_position_edit.h"

#include <optional>
#include <string_view>
#include <variant>

namespace end_editor {

    // Reads the new map and start position commands ("map.new", "map.start", "map.starts") once, at the
    // C ABI boundary (commands::parse hands them over): sizes by the engine's limits and the .endmap
    // transfer limit (NewMapSize), heights within the height map's range, 2..8 start positions for a new
    // map, so a malformed one is refused with its error before anything runs. What depends on the game (a
    // Terrain.ini type, the user Maps folder) is checked when it is sent (EditorCore).
    class NewMapCommandParser {
      public:
        // Whether `name` is one of its commands.
        bool handles(std::string_view name) const;

        std::variant<NewMap, commands::Error> parseNewMap(const commands::CommandArguments& arguments) const;

        std::variant<StartPositionEdit, commands::Error>
        parseStartPositionEdit(std::string_view name, const commands::CommandArguments& arguments) const;

      private:
        std::optional<std::int32_t> parseWhole(std::string_view text) const;
    };
}
