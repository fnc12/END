#pragma once

#include "event_responses.h"
#include "function_id.h"

namespace etg {

    // An engine event waiting for the next pass: which event function, and its responses.
    struct QueuedEvent {
        FunctionId functionId = 0;
        EventResponses eventResponses;

        bool operator==(const QueuedEvent&) const = default;
    };
}
