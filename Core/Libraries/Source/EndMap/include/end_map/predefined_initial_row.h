#pragma once

// predefined_initials: the start values of predefined variables that differ from their engine
// default (END-TRIGGERS-DESIGN.md 8.5), in order: the variable reference and the value as text
// (DepositAmount[object_type("TechOilDerrick")], 150).

#include <cstdint>
#include <string>

namespace end_map {

    struct PredefinedInitialRow {
        std::int64_t position = 0;

        std::string variable;

        std::string value;

        bool operator==(const PredefinedInitialRow&) const = default;
    };
}
