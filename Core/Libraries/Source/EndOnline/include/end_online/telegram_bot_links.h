#pragma once

#include <string>
#include <string_view>

namespace end_online {

    // The links that open the END bot's chat with /start <nonce> (the sign-in in the Telegram app):
    // tg://resolve?domain=<bot>&start=<nonce> for the installed app, and
    // https://t.me/<bot>?start=<nonce> when nothing handles tg:// (Telegram Web, or the page that
    // offers the app). Telegram's rules: the start parameter is 1..64 of [A-Za-z0-9_-]; a bot's
    // username is 5..32 of [A-Za-z0-9_]. Anything else gives no link (empty).
    class TelegramBotLinks {
      public:
        std::string appLink(std::string_view botUsername, std::string_view nonce) const;

        std::string webLink(std::string_view botUsername, std::string_view nonce) const;

        bool isStartParameter(std::string_view nonce) const;

        bool isBotUsername(std::string_view botUsername) const;
    };

}
