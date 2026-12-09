#include "end_online/sign_in_flow.h"

#include "end_online/base64_url_encoder.h"
#include "end_online/bot_sign_in_answers.h"
#include "end_online/pkce_generator.h"
#include "end_online/secure_random_source.h"
#include "end_online/telegram_bot_links.h"
#include "end_online/token_response_parser.h"

#include <nlohmann/json.hpp>

namespace end_online {

    void SignInFlow::start(std::string_view relayUrl, std::filesystem::path storePath) {
        this->cancel();
        this->failure.clear();
        this->access.clear();
        this->name.clear();
        this->endpoints.emplace(relayUrl);
        if (!this->endpoints->valid()) {
            this->fail("The online server address is not a ws:// or wss:// address.");
            return;
        }
        this->store.emplace(std::move(storePath));
        const auto refreshToken = this->store->refreshToken(this->endpoints->origin());
        if (!refreshToken) {
            this->signInState = SignInState::choosingProvider;
            return;
        }
        this->signInState = SignInState::refreshing;
        this->httpJsonRequest.start(this->endpoints->refreshUrl(),
                                    nlohmann::json({{"refresh_token", *refreshToken}}).dump());
    }

    void SignInFlow::startTelegram() {
        if (this->signInState != SignInState::choosingProvider) {
            return;
        }
        this->pkcePair = PkceGenerator().make();
        nlohmann::json body = {{"code_challenge", this->pkcePair.challenge}, {"code_challenge_method", "S256"}};
        // The browser way needs the loopback; without it the Telegram app still works.
        if (this->loopbackListener.open()) {
            this->expectedState = Base64UrlEncoder().encode(SecureRandomSource().bytes(24));
            body["state"] = this->expectedState;
            body["redirect_uri"] = this->loopbackListener.redirectUri();
        } else {
            this->expectedState.clear();
        }
        this->botSignInStart = BotSignInStart();
        this->polling = false;
        this->signInState = SignInState::startingTelegram;
        this->httpJsonRequest.cancel();
        this->httpJsonRequest.start(this->endpoints->telegramStartUrl(), body.dump());
    }

    void SignInFlow::update() {
        switch (this->signInState) {
            case SignInState::refreshing:
            case SignInState::startingTelegram:
            case SignInState::exchanging:
                this->httpJsonRequest.update();
                if (this->httpJsonRequest.done()) {
                    this->finishRequest();
                }
                break;
            case SignInState::waitingForConfirmation: {
                const auto now = PollSchedule::Clock::now();
                if (this->polling) {
                    this->httpJsonRequest.update();
                    if (this->httpJsonRequest.done()) {
                        this->polling = false;
                        this->finishPoll();
                        if (this->signInState != SignInState::waitingForConfirmation) {
                            break;
                        }
                    }
                }
                const auto callback =
                    this->expectedState.empty() ? std::nullopt : this->loopbackListener.poll(this->expectedState);
                if (callback) {
                    // Finished in the browser: the code, not the poll, gives the tokens.
                    const std::string redirectUri = this->loopbackListener.redirectUri();
                    this->loopbackListener.close();
                    this->httpJsonRequest.cancel();
                    this->polling = false;
                    this->signInState = SignInState::exchanging;
                    this->httpJsonRequest.start(this->endpoints->tokenUrl(),
                                                nlohmann::json({{"code", callback->code},
                                                                {"code_verifier", this->pkcePair.verifier},
                                                                {"redirect_uri", redirectUri}})
                                                    .dump());
                    break;
                }
                if (this->pollSchedule.expired(now)) {
                    this->fail("The sign-in took too long. Please try again.");
                    break;
                }
                if (!this->polling && this->pollSchedule.due(now)) {
                    this->pollSchedule.asked(now);
                    this->polling = true;
                    this->httpJsonRequest.start(this->endpoints->telegramPollUrl(),
                                                nlohmann::json({{"nonce", this->botSignInStart.nonce},
                                                                {"code_verifier", this->pkcePair.verifier}})
                                                    .dump());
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
        this->polling = false;
        this->botSignInStart = BotSignInStart();
        this->expectedState.clear();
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

    std::string SignInFlow::telegramAppLink() const {
        return TelegramBotLinks().appLink(this->botSignInStart.botUsername, this->botSignInStart.nonce);
    }

    std::string SignInFlow::telegramWebLink() const {
        return TelegramBotLinks().webLink(this->botSignInStart.botUsername, this->botSignInStart.nonce);
    }

    std::string SignInFlow::browserLink() const {
        if (this->botSignInStart.nonce.empty() || this->expectedState.empty() || !this->endpoints) {
            return {};
        }
        return this->endpoints->shortLoginUrl(this->botSignInStart.nonce);
    }

    void SignInFlow::finishRequest() {
        const long status = this->httpJsonRequest.status();
        const std::string body = this->httpJsonRequest.responseBody();
        if (this->signInState == SignInState::startingTelegram && status == 200) {
            this->finishTelegramStart();
            return;
        }
        if (status == 200) {
            this->finishTokens(body);
            return;
        }
        if (this->signInState == SignInState::refreshing && (status == 400 || status == 401)) {
            // Expired, signed out or replaced: the player signs in again.
            this->store->forget(this->endpoints->origin());
            this->signInState = SignInState::choosingProvider;
            return;
        }
        if (status == 0) {
            this->fail("Cannot reach the sign-in server: " + this->httpJsonRequest.failureText());
            return;
        }
        const std::string error = TokenResponseParser().errorText(body);
        this->fail(error.empty() ? "The sign-in failed (server answer " + std::to_string(status) + ")." : error);
    }

    void SignInFlow::finishTelegramStart() {
        const auto botSignInStartAnswer = BotSignInAnswers().start(this->httpJsonRequest.responseBody());
        if (!botSignInStartAnswer) {
            this->fail("The server's answer to the sign-in was not understood.");
            return;
        }
        this->botSignInStart = *botSignInStartAnswer;
        this->pollSchedule.start(PollSchedule::Clock::now(),
                                 std::chrono::seconds(this->botSignInStart.pollInterval),
                                 std::chrono::seconds(this->botSignInStart.expiresIn));
        this->signInState = SignInState::waitingForConfirmation;
    }

    void SignInFlow::finishPoll() {
        const BotPollOutcome botPollOutcome =
            BotSignInAnswers().poll(this->httpJsonRequest.status(), this->httpJsonRequest.responseBody());
        switch (botPollOutcome.result) {
            case BotPollResult::pending:
                this->pollSchedule.answered();
                break;
            case BotPollResult::slowDown:
                this->pollSchedule.slowDown();
                break;
            case BotPollResult::signedIn:
                this->loopbackListener.close();
                this->finishTokens(this->httpJsonRequest.responseBody());
                break;
            case BotPollResult::failed:
                this->fail(botPollOutcome.failureText);
                break;
        }
    }

    void SignInFlow::finishTokens(const std::string& body) {
        const auto tokenResponse = TokenResponseParser().parse(body);
        if (!tokenResponse) {
            this->fail("The server's answer to the sign-in was not understood.");
            return;
        }
        // The new refresh token replaces the old one, which no longer works.
        this->store->save(this->endpoints->origin(), tokenResponse->refreshToken);
        this->access = tokenResponse->accessToken;
        this->name = tokenResponse->displayName;
        this->signInState = SignInState::signedIn;
    }

    void SignInFlow::fail(std::string text) {
        this->httpJsonRequest.cancel();
        this->loopbackListener.close();
        this->polling = false;
        this->signInState = SignInState::failed;
        this->failure = std::move(text);
    }

}
