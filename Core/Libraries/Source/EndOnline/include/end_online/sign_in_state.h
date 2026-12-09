#pragma once

namespace end_online {

    enum class SignInState {
        idle,
        // Trying the stored refresh token.
        refreshing,
        // No usable stored sign-in: the player chooses how to sign in (startTelegram()).
        choosingProvider,
        // Asking the server for a bot login (its nonce).
        startingTelegram,
        // The bot login is open: the game polls for the confirmation in Telegram and listens on its
        // loopback port for the same login finished in the browser.
        waitingForConfirmation,
        // Exchanging the browser's code (with the PKCE verifier) for tokens.
        exchanging,
        // accessToken() and displayName() are valid.
        signedIn,
        failed,
    };

}
