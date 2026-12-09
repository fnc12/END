#pragma once

namespace end_online {

    // What one poll of a bot login said (BotSignInAnswers::poll).
    enum class BotPollResult {
        // Not confirmed in Telegram yet: ask again later.
        pending,
        // The tokens came.
        signedIn,
        // Too many requests or the server is busy: ask again, more slowly.
        slowDown,
        // The login is over (expired, used, not this game's): start again.
        failed,
    };

}
