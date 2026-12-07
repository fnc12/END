#pragma once

#include "end_online/relay_refusal_reason.h"

#include <string>

namespace end_online {

    // The relay refused the game or ended its connection; `text` is for the player.
    struct RelayRefusal {
        RelayRefusalReason relayRefusalReason = RelayRefusalReason::unknown;
        std::string text;

        bool operator==(const RelayRefusal&) const = default;
    };

}
