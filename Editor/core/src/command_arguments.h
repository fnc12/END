#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::commands {

    // The arguments of one command, after its name: the text split at its tabs, each argument's
    // escapes already decoded (CommandArgumentCodec), so a value may hold line breaks, tabs and
    // backslashes. None when the command has no tab at all; "name\t" has one empty argument.
    class CommandArguments {
      public:
        CommandArguments() = default;

        explicit CommandArguments(std::vector<std::string> values);

        std::size_t size() const;

        // "" past the end: a command's optional arguments may be left out.
        std::string_view operator[](std::size_t index) const;

        // The arguments from `index` on, joined with tabs: the last argument of a command that
        // takes the rest of the line ("" past the end).
        std::string rest(std::size_t index) const;

      private:
        std::vector<std::string> values;
    };
}
