#pragma once

#include "value_type.h"

#include <cstdint>
#include <optional>
#include <string>

namespace etg {

    // A user variable as a save game keeps it: by name and type, with its value. A variable is an
    // integer, a boolean or a player (CheckPass: format version 1): none of their values is a place of
    // the program, so a value is the same in a program another build compiled. (A variable type whose
    // value is a place, a text or a trigger, would keep what it names here.) The type and the value are
    // optional: a save without them (an older one) is not type checked and takes the new game's value.
    struct SavedVariable {
        std::string name;
        std::optional<ValueType> valueType;
        std::optional<std::int32_t> value;

        bool operator==(const SavedVariable&) const = default;
    };
}
