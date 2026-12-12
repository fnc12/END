#pragma once

#include "end_online/bot_sign_in_start.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_online {

    // Reads the server's answers about its providers and the browser's sign-in (Apple, Google; the
    // server's web/login_service.h).
    class SignInProviderAnswers {
      public:
        // The answer to POST /auth/providers: the names the game knows ("telegram", "apple", "google"),
        // unknown ones left out; nothing when it is not such an answer.
        std::optional<std::vector<std::string>> providers(std::string_view body) const;

        // The answer to POST /auth/apple/start or /auth/google/start (200): the nonce and timing, no bot
        // name; nothing when it is not a usable one.
        std::optional<BotSignInStart> browserStart(std::string_view body) const;
    };

}
