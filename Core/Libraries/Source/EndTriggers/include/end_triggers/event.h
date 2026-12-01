#pragma once

#include "expression.h"

namespace etg {

    // A line of an events block: a call of an event function. The span of its Spanned<Event> is
    // the call's.
    struct Event {
        Call call;

        bool operator==(const Event&) const = default;
    };
}
