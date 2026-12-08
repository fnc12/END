#pragma once

#include "value_type.h"

#include <cstdint>
#include <string>

namespace etg {

    // A user variable as a save game keeps it: by name and type, with its value. A variable is an
    // integer, a boolean or a player (CheckPass: format version 1): none of their values is a place of
    // the program, so a value is the same in a program another build compiled. (A variable type whose
    // value is a place, a text or a trigger, would keep what it names here.)
    struct SavedVariable {
        std::string name;
        ValueType valueType = ValueType::integer;
        std::int32_t value = 0;

        bool operator==(const SavedVariable&) const = default;
    };
}
