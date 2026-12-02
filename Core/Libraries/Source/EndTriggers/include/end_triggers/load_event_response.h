#pragma once

#include "responses.h"

#include <cstdint>

namespace etg {

    // r[target] = an event response of the event being handled (event.unit(), event.killer()).
    struct LoadEventResponse {
        Responses responses = Responses::unit;
        std::uint32_t targetRegister = 0;

        bool operator==(const LoadEventResponse&) const = default;
    };
}
