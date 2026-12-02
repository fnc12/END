#pragma once

#include "command_arguments.h"
#include "commands.h"

#include <string>
#include <string_view>
#include <variant>

namespace end_editor::commands {

    // The escapes of a command's arguments (editor_core_c.h, README "Commands"). A command is one
    // line of text with its arguments separated by tabs, so an argument writes a line break as \n,
    // a tab as \t and a backslash as \; any other backslash is refused. The C ABI and the agent
    // server read every command through decode() once, so the rest of the core sees plain values;
    // clients and scripts that build commands write each argument with encode().
    class CommandArgumentCodec {
      public:
        // `text` with its line breaks, tabs and backslashes escaped (a "\r\n" is one line break).
        std::string encode(std::string_view text) const;

        // The arguments after a command's name (the text after its first tab), split at the tabs
        // and decoded; error:bad_argument naming the escape when one is not \n, \t or \\.
        std::variant<CommandArguments, Error> decode(std::string_view text) const;
    };
}
