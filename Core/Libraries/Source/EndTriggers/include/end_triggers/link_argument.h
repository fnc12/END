#pragma once

#include <cstdint>
#include <string>
#include <variant>

namespace etg {

    // A constant argument of a constant call: an integer (or boolean) folded at compile time, or a
    // text (a name).
    struct LinkArgument {
        std::variant<std::int32_t, std::string> value;

        bool operator==(const LinkArgument&) const = default;
    };
}
