#include "end_online/telegram_bot_links.h"

namespace end_online {

    namespace {

        bool isAlphanumeric(char character) {
            return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
                   (character >= '0' && character <= '9');
        }

    }

    std::string TelegramBotLinks::appLink(std::string_view botUsername, std::string_view nonce) const {
        if (!this->isBotUsername(botUsername) || !this->isStartParameter(nonce)) {
            return {};
        }
        return "tg://resolve?domain=" + std::string(botUsername) + "&start=" + std::string(nonce);
    }

    std::string TelegramBotLinks::webLink(std::string_view botUsername, std::string_view nonce) const {
        if (!this->isBotUsername(botUsername) || !this->isStartParameter(nonce)) {
            return {};
        }
        return "https://t.me/" + std::string(botUsername) + "?start=" + std::string(nonce);
    }

    bool TelegramBotLinks::isStartParameter(std::string_view nonce) const {
        if (nonce.empty() || nonce.size() > 64) {
            return false;
        }
        for (const char character : nonce) {
            if (!isAlphanumeric(character) && character != '_' && character != '-') {
                return false;
            }
        }
        return true;
    }

    bool TelegramBotLinks::isBotUsername(std::string_view botUsername) const {
        if (botUsername.size() < 5 || botUsername.size() > 32) {
            return false;
        }
        for (const char character : botUsername) {
            if (!isAlphanumeric(character) && character != '_') {
                return false;
            }
        }
        return true;
    }

}
