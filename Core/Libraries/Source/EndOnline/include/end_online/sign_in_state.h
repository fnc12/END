#pragma once

namespace end_online {

    enum class SignInState {
        idle,
        // Trying the stored refresh token.
        refreshing,
        // The browser is open on the login page; the game waits for it on its loopback port.
        waitingForBrowser,
        // Exchanging the code (with the PKCE verifier) for tokens.
        exchanging,
        // accessToken() and displayName() are valid.
        signedIn,
        failed,
    };

}
