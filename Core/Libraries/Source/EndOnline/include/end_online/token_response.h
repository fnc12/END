#pragma once

#include <cstdint>
#include <string>

namespace end_online {

    // The server's answer to a code exchange or a refresh (its web/login_service.h).
    struct TokenResponse {
        std::string accessToken;
        std::int64_t accessTokenExpiresIn = 0;
        std::string refreshToken;
        std::int64_t accountId = 0;
        // The player's name (from Telegram), UTF-8.
        std::string displayName;
    };

}
