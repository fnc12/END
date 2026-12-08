#pragma once

#include "end_online/http_json_request.h"
#include "end_online/loopback_listener.h"
#include "end_online/pkce_pair.h"
#include "end_online/sign_in_endpoints.h"
#include "end_online/sign_in_state.h"
#include "end_online/sign_in_store.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace end_online {

    // Signs the player in to the END server, never blocking (update() from the game's loop):
    // 1. a stored refresh token (SignInStore) is exchanged for fresh tokens;
    // 2. without one, or when the server no longer takes it, the system browser opens the server's
    //    login page (OAuth 2.0 code flow with PKCE, RFC 7636, and a loopback redirect, RFC 8252: the
    //    game listens once on 127.0.0.1 at a random port; the state must come back unchanged);
    // 3. the code is exchanged, with the PKCE verifier, for an access token (the relay's hello) and a
    //    refresh token (stored for the next time).
    // The refresh token rotates on every use; the store always holds the newest.
    class SignInFlow {
      public:
        using BrowserOpener = std::function<bool(const std::string& url)>;

        // `relayUrl` gives the server (SignInEndpoints); `storePath` is the refresh token file.
        void start(std::string_view relayUrl, std::filesystem::path storePath, BrowserOpener browserOpener);

        void update();

        void cancel();

        SignInState state() const;

        // Valid when signed in.
        const std::string& accessToken() const;

        // The player's name from the server (UTF-8), valid when signed in.
        const std::string& displayName() const;

        // Why it failed, for the player.
        const std::string& failureText() const;

        // The login page's address once the browser should be open (to show when it could not open).
        const std::string& loginUrl() const;

        bool browserOpened() const;

      private:
        void openBrowser();

        void finishRequest();

        void fail(std::string text);

        std::optional<SignInEndpoints> endpoints;
        std::optional<SignInStore> store;
        BrowserOpener browserOpener;
        SignInState signInState = SignInState::idle;
        HttpJsonRequest httpJsonRequest;
        LoopbackListener loopbackListener;
        PkcePair pkcePair;
        std::string expectedState;
        std::string login;
        bool opened = false;
        std::chrono::steady_clock::time_point browserDeadline;
        std::string access;
        std::string name;
        std::string failure;
    };

}
