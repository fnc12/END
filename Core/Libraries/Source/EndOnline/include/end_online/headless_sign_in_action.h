#pragma once

namespace end_online {

    // What a game without a window does next while it signs in (HeadlessSignInPlan::next).
    enum class HeadlessSignInAction {
        // The flow is busy (a request, the poll): advance it and ask again.
        wait,
        // SignInFlow::startTelegram().
        startTelegram,
        // SignInFlow::startBrowser(provider()).
        startBrowser,
        // The login is open: print its links once, for the person who confirms it.
        showLinks,
        // Signed in: connect to the relay with the access token.
        connect,
        // Only the stored sign-in was allowed, and there is none the server still takes.
        failNoStoredSignIn,
        // The server does not offer the provider that was asked for.
        failProviderNotOffered,
        // The flow failed (SignInFlow::failureText()).
        failSignIn,
    };

}
