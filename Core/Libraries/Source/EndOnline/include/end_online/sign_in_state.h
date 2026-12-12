#pragma once

namespace end_online {

    enum class SignInState {
        idle,
        // Trying the stored refresh token.
        refreshing,
        // No usable stored sign-in: asking the server which providers it has.
        listingProviders,
        // The player chooses how to sign in (startTelegram(), startBrowser()).
        choosingProvider,
        // Asking the server for an Apple or Google login (its nonce).
        startingBrowser,
        // Asking the server for a bot login (its nonce).
        startingTelegram,
        // The login is open: the game polls for the confirmation (in Telegram, or Apple's or Google's
        // page in the browser) and, for Telegram, listens on its loopback port for the same login
        // finished with the widget.
        waitingForConfirmation,
        // Exchanging the browser's code (with the PKCE verifier) for tokens.
        exchanging,
        // accessToken() and displayName() are valid.
        signedIn,
        failed,
    };

}
