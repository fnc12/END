#include "end_online/sign_in_endpoints.h"

#include "end_online/url_encoder.h"

namespace end_online {

    SignInEndpoints::SignInEndpoints(std::string_view relayUrl) {
        std::string_view scheme;
        std::string_view rest;
        if (relayUrl.substr(0, 6) == "wss://") {
            scheme = "https://";
            rest = relayUrl.substr(6);
        } else if (relayUrl.substr(0, 5) == "ws://") {
            scheme = "http://";
            rest = relayUrl.substr(5);
        } else {
            return;
        }
        const std::string_view authority = rest.substr(0, rest.find_first_of("/?#"));
        // No user information in an address the game sends secrets to.
        if (authority.empty() || authority.find('@') != std::string_view::npos) {
            return;
        }
        this->originText = std::string(scheme) + std::string(authority);
    }

    bool SignInEndpoints::valid() const {
        return !this->originText.empty();
    }

    const std::string& SignInEndpoints::origin() const {
        return this->originText;
    }

    std::string SignInEndpoints::loginUrl(std::string_view state, std::string_view codeChallenge,
                                          std::string_view redirectUri) const {
        const UrlEncoder urlEncoder;
        return this->originText + "/login?state=" + urlEncoder.encode(state) +
               "&code_challenge=" + urlEncoder.encode(codeChallenge) + "&code_challenge_method=S256&redirect_uri=" +
               urlEncoder.encode(redirectUri);
    }

    std::string SignInEndpoints::tokenUrl() const {
        return this->originText + "/auth/token";
    }

    std::string SignInEndpoints::refreshUrl() const {
        return this->originText + "/auth/refresh";
    }

    std::string SignInEndpoints::logoutUrl() const {
        return this->originText + "/auth/logout";
    }

    std::string SignInEndpoints::telegramStartUrl() const {
        return this->originText + "/auth/telegram/start";
    }

    std::string SignInEndpoints::telegramPollUrl() const {
        return this->originText + "/auth/telegram/poll";
    }

    std::string SignInEndpoints::providersUrl() const {
        return this->originText + "/auth/providers";
    }

    std::string SignInEndpoints::startUrl(std::string_view provider) const {
        return this->originText + "/auth/" + UrlEncoder().encode(provider) + "/start";
    }

    std::string SignInEndpoints::pollUrl() const {
        return this->originText + "/auth/poll";
    }

    std::string SignInEndpoints::shortLoginUrl(std::string_view nonce) const {
        return this->originText + "/login?n=" + UrlEncoder().encode(nonce);
    }

}
