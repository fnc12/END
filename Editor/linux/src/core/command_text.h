#pragma once

#include <string>
#include <string_view>

namespace end_editor::client {

    // A command line for the core (editor_core_c.h): its name and arguments, tab separated, each argument escaped
    // the way the core reads it once (a line break \n, a tab \t, a backslash \; "\r\n" is one line break). Every
    // command with text from the user or a path goes through it.
    //
    //     CommandText("map.open").argument(path).text()
    class CommandText {
      public:
        explicit CommandText(std::string_view name);

        // One argument, escaped.
        CommandText& argument(std::string_view value);

        // A number in the C locale's form, as the core reads it ("12.5", "-3").
        CommandText& number(double value);

        CommandText& integer(long long value);

        // An argument written as it is (already in the command form: an empty one, a list of ids).
        CommandText& raw(std::string_view value);

        const std::string& text() const;

      private:
        std::string line;
    };
}
