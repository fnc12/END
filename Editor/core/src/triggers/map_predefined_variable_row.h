#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_predefined_variables: A predefined variable with its keys (END-TRIGGERS-DESIGN.md 8): DepositAmount of every object
    // type with an oil income, then the map's initial values of keys not among them. `keys` is the
    // reference's text (DepositAmount[object_type("TechOilDerrick")]), `label` how the list shows it,
    // `default_value` the engine's start value ("" unknown), `initial_value` the map's ("" none).
    // Purple when the map gives it a start value other than its default (12.1).
    struct MapPredefinedVariableRow {
        std::int64_t id = 0;
        std::string name;
        std::string displayName;
        std::string reference;
        std::string label;
        std::string valueType;
        std::string defaultValue;
        std::string initialValue;
        std::string error;
        bool purple = false;
    };
}
