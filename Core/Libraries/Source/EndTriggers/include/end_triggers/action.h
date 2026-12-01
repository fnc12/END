#pragma once

#include "call.h"
#include "comment.h"
#include "if_then_else.h"
#include "set_variable.h"

#include <variant>

namespace etg {

    // One line of an actions block: a call of an action, set, if, or a comment.
    struct Action {
        std::variant<Call, SetVariable, IfThenElse, Comment> node;

        bool operator==(const Action&) const = default;
    };
}
