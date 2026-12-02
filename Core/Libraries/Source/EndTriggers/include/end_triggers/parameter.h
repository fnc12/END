#pragma once

#include "name_kind.h"
#include "range.h"
#include "value_type.h"

#include <optional>
#include <string_view>

namespace etg {

    // A parameter of a function of the table.
    struct Parameter {
        std::string_view name{};
        ValueType valueType = ValueType::integer;
        std::string_view defaultText{};  // the GUI's default argument, in the text form
        std::optional<Range> range{};  // a constant argument outside it is an error
        bool constantOnly = false;  // the argument must be a constant (known at load)
        bool everyType = false;  // an object type parameter that takes object_type("") (every type)
        NameKind nameKind = NameKind::none;
    };
}
