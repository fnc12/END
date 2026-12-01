#pragma once

#include <cstdint>

namespace etg {

    // What a function of the table is: an event, a call that returns a value, or an action.
    enum class FunctionKind : std::uint8_t {
        event,
        call,
        action,
    };
}
