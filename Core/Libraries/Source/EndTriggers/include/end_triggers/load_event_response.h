#pragma once

#include "responses.h"

#include <cstdint>

namespace etg {

    // r[target] = an event response of the event being handled (event.object(), event.killer(), event.death_type(),
    // event.kill_scored()); responses is the one bit of the response.
    struct LoadEventResponse {
        Responses responses = Responses::object;
        std::uint32_t targetRegister = 0;

        bool operator==(const LoadEventResponse&) const = default;
    };
}
