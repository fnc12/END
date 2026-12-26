/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "command_arguments.h"
#include "commands.h"
#include "slot_rules/commands/slot_rules_edit.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace end_editor {

    // Reads a command of the map's slot rules ("map.slots.*", "map.rules.*") once, at the C ABI boundary
    // (commands::parse hands it over): positions, column names and the values of the columns that have a fixed set of
    // them checked, so a malformed one is refused with its error before anything runs. Whether the rules can be
    // played is the slot rules' check (SlotRulesCheck), after the edit.
    class SlotRulesCommandParser {
      public:
        // Whether `name` is one of its commands.
        bool handles(std::string_view name) const;

        // `name` is the whole command name ("map.slots.set"), `arguments` what follows it (decoded).
        std::variant<SlotRulesEdit, commands::Error> parse(std::string_view name,
                                                           const commands::CommandArguments& arguments) const;

      private:
        std::variant<SlotRulesEdit, commands::Error> parseSetMapSlot(std::string_view name,
                                                                     const commands::CommandArguments& arguments) const;

        std::variant<SlotRulesEdit, commands::Error> parseSetMapRule(std::string_view name,
                                                                     const commands::CommandArguments& arguments) const;

        // A slot's position: 0 .. the lobby's last slot.
        std::optional<std::int64_t> parsePosition(std::string_view text) const;

        // Why `value` is not one of the column's values, "" when it is (or the column takes any text).
        std::string checkValue(MapSlotColumn mapSlotColumn, std::string_view value) const;

        commands::Error error(std::string_view code, std::string note) const;

        commands::Error missing(std::string_view name, std::string_view what) const;

        commands::Error bad(std::string_view name, std::string_view what) const;
    };
}
