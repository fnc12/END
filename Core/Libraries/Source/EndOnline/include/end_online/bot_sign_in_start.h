#pragma once

#include <cstdint>
#include <string>

namespace end_online {

    // The server's answer to POST /auth/telegram/start: the login's nonce (the bot's start parameter)
    // and how to wait for it.
    struct BotSignInStart {
        std::string nonce;
        std::string botUsername;
        std::int64_t expiresIn = 0;
        std::int64_t pollInterval = 0;
    };

}
