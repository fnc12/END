#pragma once

#include "expression.h"
#include "value_type.h"

#include <string>

namespace etg {

    // variable integer Name = constant: a user variable and its start value.
    struct Variable {
        std::string name;
        ValueType valueType = ValueType::integer;
        Expression initialExpression;

        bool operator==(const Variable&) const = default;
    };
}
