#include "end_online/sign_in_flow.h"

#include "end_online/base64_url_encoder.h"
#include "end_online/pkce_generator.h"
#include "end_online/secure_random_source.h"
#include "end_online/token_response_parser.h"

#include <nlohmann/json.hpp>

namespace end_online {

    namespace {

        // The login page and Telegram's confirmation take a person a minute; ten is generous.
        constexpr std::chrono::minutes browserTimeout{10};

    }

    void SignInFlow::start(std::string_view relayUrl, std::filesystem::path storePath, BrowserOpener browserOpener) {
        this->cancel();
        this->failure.clear();
        this->access.clear();
        this->name.clear();
        this->browserOpener = std::move(browserOpener);
        this->endpoints.emplace(relayUrl);
        if (!this->endpoints->valid()) {
            this->fail("The online server address is not a ws:// or wss:// address.");
            return;
        }
        this->store.emplace(std::move(storePath));
        const auto refreshToken = this->store->refreshToken(this->endpoints->origin());
        if (!refreshToken) {
            this->openBrowser();
            return;
        }
        this->signInState = SignInState::refreshing;
        this->httpJsonRequest.start(this->endpoints->refreshUrl(),
                                    nlohmann::json({{"refresh_token", *refreshToken}}).dump());
    }

    void SignInFlow::update() {
        switch (this->signInState) {
            case SignInState::refreshing:
            case SignInState::exchanging:
                this->httpJsonRequest.update();
                if (this->httpJsonRequest.done()) {
                    this->finishRequest();
                }
                break;
            case SignInState::waitingForBrowser: {
                const auto callback = this->loopbackListener.poll(this->expectedState);
                if (callback) {
                    const std::string redirectUri = this->loopbackListener.redirectUri();
                    this->loopbackListener.close();
                    this->signInState = SignInState::exchanging;
                    this->httpJsonRequest.start(this->endpoints->tokenUrl(),
                                                nlohmann::json({{"code", callback->code},
                                                                {"code_verifier", this->pkcePair.verifier},
                                                                {"redirect_uri", redirectUri}})
                                                    .dump());
                } else if (std::chrono::steady_clock::now() > this->browserDeadline) {
                    this->fail("The sign-in in the browser took too long. Please try again.");
                }
                break;
            }
            default:
                break;
        }
    }

    void SignInFlow::cancel() {
        this->httpJsonRequest.cancel();
        this->loopbackListener.close();
        this->signInState = SignInState::idle;
        this->opened = false;
        this->login.clear();
    }

    SignInState SignInFlow::state() const {
        return this->signInState;
    }

    const std::string& SignInFlow::accessToken() const {
        return this->access;
    }

    const std::string& SignInFlow::displayName() const {
        return this->name;
    }

    const std::string& SignInFlow::failureText() const {
        return this->failure;
    }

    const std::string& SignInFlow::loginUrl() const {
        return this->login;
    }

    bool SignInFlow::browserOpened() const {
        return this->opened;
    }

    void SignInFlow::openBrowser() {
        if (!this->loopbackListener.open()) {
            this->fail(this->loopbackListener.failureText());
            return;
        }
        this->pkcePair = PkceGenerator().make();
        this->expectedState = Base64UrlEncoder().encode(SecureRandomSource().bytes(24));
        this->login = this->endpoints->loginUrl(this->expectedState, this->pkcePair.challenge,
                                                this->loopbackListener.redirectUri());
        this->signInState = SignInState::waitingForBrowser;
        this->browserDeadline = std::chrono::steady_clock::now() + browserTimeout;
        this->opened = this->browserOpener && this->browserOpener(this->login);
    }

    void SignInFlow::finishRequest() {
        const bool refreshing = this->signInState == SignInState::refreshing;
        const long status = this->httpJsonRequest.status();
        const TokenResponseParser tokenResponseParser;
        if (status == 200) {
            const auto tokenResponse = tokenResponseParser.parse(this->httpJsonRequest.responseBody());
            if (!tokenResponse) {
                this->fail("The server's answer to the sign-in was not understood.");
                return;
            }
            // The new refresh token replaces the old one, which no longer works.
            this->store->save(this->endpoints->origin(), tokenResponse->refreshToken);
            this->access = tokenResponse->accessToken;
            this->name = tokenResponse->displayName;
            this->signInState = SignInState::signedIn;
            return;
        }
        if (refreshing && (status == 400 || status == 401)) {
            // Expired, signed out or replaced: sign in again in the browser.
            this->store->forget(this->endpoints->origin());
            this->openBrowser();
            return;
        }
        if (status == 0) {
            this->fail("Cannot reach the sign-in server: " + this->httpJsonRequest.failureText());
            return;
        }
        const std::string error = tokenResponseParser.errorText(this->httpJsonRequest.responseBody());
        this->fail(error.empty() ? "The sign-in failed (server answer " + std::to_string(status) + ")." : error);
    }

    void SignInFlow::fail(std::string text) {
        this->httpJsonRequest.cancel();
        this->loopbackListener.close();
        this->signInState = SignInState::failed;
        this->failure = std::move(text);
    }

}
