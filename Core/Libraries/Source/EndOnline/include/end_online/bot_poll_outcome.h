#pragma once

#include "end_online/bot_poll_result.h"
#include "end_online/token_response.h"

#include <optional>
#include <string>

namespace end_online {

    struct BotPollOutcome {
        BotPollResult result = BotPollResult::failed;
        // With signedIn.
        std::optional<TokenResponse> tokens;
        // With failed: why, for the player.
        std::string failureText;
    };

}
