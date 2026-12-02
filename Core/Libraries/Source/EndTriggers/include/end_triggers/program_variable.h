#pragma once

#include "value_type.h"

#include <string>

namespace etg {

    // A user variable of the program; its value lives in the process.
    struct ProgramVariable {
        std::string name;
        ValueType valueType = ValueType::integer;

        bool operator==(const ProgramVariable&) const = default;
    };
}
