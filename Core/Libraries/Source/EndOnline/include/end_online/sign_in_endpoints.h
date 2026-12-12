#pragma once

#include <string>
#include <string_view>

namespace end_online {

    // The END server's sign-in addresses, from the relay's: wss://lobby.endrts.com/relay gives
    // https://lobby.endrts.com/login and /auth/...; ws://host:port/relay (a test server) gives
    // http://host:port/... The server's web/login_service.h describes each.
    class SignInEndpoints {
      public:
        explicit SignInEndpoints(std::string_view relayUrl);

        // False when the relay address is not ws:// or wss://.
        bool valid() const;

        // "https://lobby.endrts.com" (what the stored refresh token belongs to).
        const std::string& origin() const;

        std::string loginUrl(std::string_view state, std::string_view codeChallenge, std::string_view redirectUri) const;

        std::string tokenUrl() const;

        std::string refreshUrl() const;

        std::string logoutUrl() const;

        // The sign-in through the Telegram bot's chat: POST /auth/telegram/start and /auth/telegram/poll.
        std::string telegramStartUrl() const;

        std::string telegramPollUrl() const;

        // The providers the server offers: POST /auth/providers.
        std::string providersUrl() const;

        // The browser's sign-in (Apple, Google): POST /auth/<provider>/start, and the poll of any login.
        std::string startUrl(std::string_view provider) const;

        std::string pollUrl() const;

        // The same login in the browser, short enough to show and copy: <origin>/login?n=<nonce>.
        std::string shortLoginUrl(std::string_view nonce) const;

      private:
        std::string originText;
    };

}
