#include "end_online/sign_in_provider_answers.h"

#include "end_online/telegram_bot_links.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace end_online {

    std::optional<std::vector<std::string>> SignInProviderAnswers::providers(std::string_view body) const {
        const nlohmann::json json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return std::nullopt;
        }
        const auto list = json.find("providers");
        if (list == json.end() || !list->is_array()) {
            return std::nullopt;
        }
        std::vector<std::string> names;
        for (const nlohmann::json& entry : *list) {
            if (!entry.is_string()) {
                continue;
            }
            const std::string name = entry.get<std::string>();
            if ((name == "telegram" || name == "apple" || name == "google") &&
                std::find(names.begin(), names.end(), name) == names.end()) {
                names.push_back(name);
            }
        }
        return names;
    }

    std::optional<BotSignInStart> SignInProviderAnswers::browserStart(std::string_view body) const {
        const nlohmann::json json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return std::nullopt;
        }
        const auto nonce = json.find("nonce");
        const auto expiresIn = json.find("expires_in");
        const auto pollInterval = json.find("poll_interval");
        if (nonce == json.end() || !nonce->is_string() || expiresIn == json.end() || !expiresIn->is_number_integer() ||
            pollInterval == json.end() || !pollInterval->is_number_integer()) {
            return std::nullopt;
        }
        BotSignInStart botSignInStart;
        botSignInStart.nonce = nonce->get<std::string>();
        botSignInStart.expiresIn = expiresIn->get<std::int64_t>();
        botSignInStart.pollInterval = pollInterval->get<std::int64_t>();
        // The nonce goes into the browser link: the same URL-safe characters as a Telegram start parameter.
        if (!TelegramBotLinks().isStartParameter(botSignInStart.nonce) || botSignInStart.expiresIn <= 0 ||
            botSignInStart.pollInterval <= 0) {
            return std::nullopt;
        }
        return botSignInStart;
    }

}
