#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // Numbers as the core reads and writes them: the C locale's form whatever the user's locale is ("1500.25", never
    // "1500,25"), at most four decimals, no trailing zeros.
    class NumberText {
      public:
        std::string format(double value) const;

        // A number typed by the user (spaces around it allowed); nothing when it is not one.
        std::optional<double> parse(std::string_view text) const;
    };
}
