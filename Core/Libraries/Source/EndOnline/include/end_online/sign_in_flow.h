#pragma once

#include "end_online/bot_sign_in_start.h"
#include "end_online/http_json_request.h"
#include "end_online/loopback_listener.h"
#include "end_online/pkce_pair.h"
#include "end_online/poll_schedule.h"
#include "end_online/sign_in_endpoints.h"
#include "end_online/sign_in_state.h"
#include "end_online/sign_in_store.h"

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace end_online {

    // Signs the player in to the END server, never blocking (update() from the game's loop):
    // 1. a stored refresh token (SignInStore) is exchanged for fresh tokens; signed in, done;
    // 2. without one, or when the server no longer takes it: choosingProvider, and the game asks the
    //    player (its sign-in window). Telegram now; Apple and Google later, each one more start method.
    // 3. startTelegram(): a PKCE pair (RFC 7636) and a state; the loopback listener opens (RFC 8252);
    //    the server gives a bot login (POST /auth/telegram/start). Then two ways finish it:
    //    - the Telegram app: telegramAppLink() (tg://...) or telegramWebLink() (https://t.me/...) opens
    //      the bot's chat with /start <nonce>; the game polls POST /auth/telegram/poll with the verifier
    //      (PollSchedule) until the tokens come;
    //    - the browser: browserLink() (<origin>/login?n=<nonce>) is the same login with Telegram's widget;
    //      it ends on the loopback with a code, exchanged with the verifier.
    // The refresh token rotates on every use; the store always holds the newest.
    class SignInFlow {
      public:
        // `relayUrl` gives the server (SignInEndpoints); `storePath` is the refresh token file.
        void start(std::string_view relayUrl, std::filesystem::path storePath);

        // From choosingProvider: the sign-in through Telegram.
        void startTelegram();

        void update();

        void cancel();

        SignInState state() const;

        // Valid when signed in.
        const std::string& accessToken() const;

        // The player's name from the server (UTF-8), valid when signed in.
        const std::string& displayName() const;

        // Why it failed, for the player.
        const std::string& failureText() const;

        // While waitingForConfirmation (empty before).
        std::string telegramAppLink() const;

        std::string telegramWebLink() const;

        // Empty when the loopback listener could not open (then only the Telegram app works).
        std::string browserLink() const;

      private:
        void finishRequest();

        void finishTelegramStart();

        void finishPoll();

        void finishTokens(const std::string& body);

        void fail(std::string text);

        std::optional<SignInEndpoints> endpoints;
        std::optional<SignInStore> store;
        SignInState signInState = SignInState::idle;
        HttpJsonRequest httpJsonRequest;
        LoopbackListener loopbackListener;
        PkcePair pkcePair;
        std::string expectedState;
        BotSignInStart botSignInStart;
        PollSchedule pollSchedule;
        bool polling = false;
        std::string access;
        std::string name;
        std::string failure;
    };

}
