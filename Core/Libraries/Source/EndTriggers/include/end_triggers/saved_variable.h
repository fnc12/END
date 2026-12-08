#pragma once

#include "text_constant.h"
#include "value_type.h"

#include <cstdint>
#include <optional>
#include <string>

namespace etg {

    // A user variable as a save game keeps it: by name and type. A value that is an index into the
    // program (a text value: its TextConstant; a trigger value: the trigger's place) is kept as what it
    // stands for, so it is found again in a program another build compiled; every other value (an
    // integer, a boolean, a player index, an object ID, an engine value of a link) is kept as it is.
    struct SavedVariable {
        std::string name;
        ValueType valueType = ValueType::integer;
        std::int32_t value = 0;
        // A text value: the text it names (none when the value names no text of the program).
        std::optional<TextConstant> text;
        // A trigger value: the trigger's name (none when the value names no trigger).
        std::optional<std::string> triggerName;

        bool operator==(const SavedVariable&) const = default;
    };
}
