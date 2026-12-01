#pragma once

#include "expression.h"
#include "spanned.h"
#include "value_type.h"

#include <string>

namespace etg {

    // variable integer Name = constant: a user variable and its start value.
    struct Variable {
        std::string name;
        ValueType valueType = ValueType::integer;
        Spanned<Expression> initialExpression;

        bool operator==(const Variable&) const = default;
    };
}
