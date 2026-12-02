#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace end_editor {

    // A predefined variable with keys the map can give a start value (map_predefined_variables):
    // DepositAmount[object_type("TechOilDerrick")], shown as "TechOilDerrick", default 200.
    struct PredefinedVariableKey {
        std::string name;  // DepositAmount
        std::string reference;  // its text form with the keys
        std::string label;
        std::optional<std::int32_t> defaultValue;
    };
}
