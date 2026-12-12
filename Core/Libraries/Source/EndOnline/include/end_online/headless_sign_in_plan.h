#pragma once

#include "end_online/headless_sign_in_action.h"
#include "end_online/sign_in_state.h"

#include <string>
#include <string_view>
#include <vector>

namespace end_online {

    // How a game without a window signs in (the END bot host: -lanTest with -lanTestSignIn), on top of SignInFlow:
    // - "stored": only the refresh token kept in the user data folder (SignInStore); without one the game stops
    //   and says how to sign in once;
    // - "telegram", "apple" or "google": the stored token first; when there is none the server still takes, a new
    //   login of that provider, whose links the game prints; somebody opens one and confirms, the game polls.
    // The flow saves every new refresh token itself (it rotates on each use).
    class HeadlessSignInPlan {
      public:
        explicit HeadlessSignInPlan(std::string_view mode);

        // One of the modes above.
        bool valid() const;

        // The provider of a new login ("telegram", "apple", "google"); empty for "stored".
        const std::string& provider() const;

        // The next step in `signInState`: `availableProviders` as the server listed them (valid in
        // choosingProvider), `linksShown` whether the open login's links were printed already.
        HeadlessSignInAction next(SignInState signInState, const std::vector<std::string>& availableProviders,
                                  bool linksShown) const;

      private:
        std::string requestedProvider;
        bool knownMode = false;
    };

}
