#include "end_online/bot_sign_in_answers.h"

#include "end_online/telegram_bot_links.h"
#include "end_online/token_response_parser.h"

#include <nlohmann/json.hpp>

namespace end_online {

    std::optional<BotSignInStart> BotSignInAnswers::start(std::string_view body) const {
        const nlohmann::json json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return std::nullopt;
        }
        const auto nonce = json.find("nonce");
        const auto botUsername = json.find("bot_username");
        const auto expiresIn = json.find("expires_in");
        const auto pollInterval = json.find("poll_interval");
        if (nonce == json.end() || !nonce->is_string() || botUsername == json.end() || !botUsername->is_string() ||
            expiresIn == json.end() || !expiresIn->is_number_integer() || pollInterval == json.end() ||
            !pollInterval->is_number_integer()) {
            return std::nullopt;
        }
        BotSignInStart botSignInStart;
        botSignInStart.nonce = nonce->get<std::string>();
        botSignInStart.botUsername = botUsername->get<std::string>();
        botSignInStart.expiresIn = expiresIn->get<std::int64_t>();
        botSignInStart.pollInterval = pollInterval->get<std::int64_t>();
        const TelegramBotLinks telegramBotLinks;
        if (!telegramBotLinks.isStartParameter(botSignInStart.nonce) ||
            !telegramBotLinks.isBotUsername(botSignInStart.botUsername) || botSignInStart.expiresIn <= 0 ||
            botSignInStart.pollInterval <= 0) {
            return std::nullopt;
        }
        return botSignInStart;
    }

    BotPollOutcome BotSignInAnswers::poll(long status, std::string_view body) const {
        BotPollOutcome botPollOutcome;
        const TokenResponseParser tokenResponseParser;
        if (status == 202) {
            botPollOutcome.result = BotPollResult::pending;
            return botPollOutcome;
        }
        if (status == 200) {
            botPollOutcome.tokens = tokenResponseParser.parse(body);
            if (botPollOutcome.tokens) {
                botPollOutcome.result = BotPollResult::signedIn;
            } else {
                botPollOutcome.failureText = "The server's answer to the sign-in was not understood.";
            }
            return botPollOutcome;
        }
        if (status == 0 || status == 429 || status >= 500) {
            botPollOutcome.result = BotPollResult::slowDown;
            return botPollOutcome;
        }
        botPollOutcome.failureText = tokenResponseParser.errorText(body);
        if (botPollOutcome.failureText.empty()) {
            botPollOutcome.failureText = "The sign-in failed (server answer " + std::to_string(status) + ").";
        }
        return botPollOutcome;
    }

}
