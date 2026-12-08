#include "end_online/token_response_parser.h"

#include <nlohmann/json.hpp>

namespace end_online {

    std::optional<TokenResponse> TokenResponseParser::parse(std::string_view body) const {
        const nlohmann::json json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return std::nullopt;
        }
        const auto accessToken = json.find("access_token");
        const auto refreshToken = json.find("refresh_token");
        const auto expiresIn = json.find("access_token_expires_in");
        const auto account = json.find("account");
        if (accessToken == json.end() || !accessToken->is_string() || refreshToken == json.end() ||
            !refreshToken->is_string() || expiresIn == json.end() || !expiresIn->is_number_integer() ||
            account == json.end() || !account->is_object()) {
            return std::nullopt;
        }
        const auto accountId = account->find("id");
        const auto displayName = account->find("display_name");
        if (accountId == account->end() || !accountId->is_number_integer() || displayName == account->end() ||
            !displayName->is_string()) {
            return std::nullopt;
        }
        TokenResponse tokenResponse;
        tokenResponse.accessToken = accessToken->get<std::string>();
        tokenResponse.accessTokenExpiresIn = expiresIn->get<std::int64_t>();
        tokenResponse.refreshToken = refreshToken->get<std::string>();
        tokenResponse.accountId = accountId->get<std::int64_t>();
        tokenResponse.displayName = displayName->get<std::string>();
        if (tokenResponse.accessToken.empty() || tokenResponse.refreshToken.empty()) {
            return std::nullopt;
        }
        return tokenResponse;
    }

    std::string TokenResponseParser::errorText(std::string_view body) const {
        const nlohmann::json json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return {};
        }
        const auto error = json.find("error");
        if (error == json.end() || !error->is_string()) {
            return {};
        }
        return error->get<std::string>();
    }

}
