#pragma once

#include "end_online/bot_poll_outcome.h"
#include "end_online/bot_sign_in_start.h"

#include <optional>
#include <string_view>

namespace end_online {

    // Reads the server's answers of the sign-in through the bot (the server's web/login_service.h).
    class BotSignInAnswers {
      public:
        // The answer to POST /auth/telegram/start (200); nothing when it is not a usable one (a nonce
        // that is no start parameter, a bot name that is no bot's).
        std::optional<BotSignInStart> start(std::string_view body) const;

        // The answer to POST /auth/telegram/poll: 202 pending, 200 the tokens, 429/5xx/no answer slow
        // down, any other refusal failed (with the server's words when it gave some).
        BotPollOutcome poll(long status, std::string_view body) const;
    };

}
