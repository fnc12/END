#pragma once

#include "call.h"
#include "comment.h"
#include "if_then_else.h"
#include "set_variable.h"

#include <variant>

namespace etg {

    // One line of an actions block: a call of an action, set, if, or a comment. The span of its
    // Spanned<Action> is the line; an if's is its header, "if" to the end of the condition.
    struct Action {
        std::variant<Call, SetVariable, IfThenElse, Comment> node;

        bool operator==(const Action&) const = default;
    };
}
