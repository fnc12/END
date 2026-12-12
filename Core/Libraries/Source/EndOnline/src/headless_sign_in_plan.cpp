#include "end_online/headless_sign_in_plan.h"

#include <algorithm>

namespace end_online {

    HeadlessSignInPlan::HeadlessSignInPlan(std::string_view mode) {
        if (mode == "stored") {
            this->knownMode = true;
        } else if (mode == "telegram" || mode == "apple" || mode == "google") {
            this->knownMode = true;
            this->requestedProvider = std::string(mode);
        }
    }

    bool HeadlessSignInPlan::valid() const {
        return this->knownMode;
    }

    const std::string& HeadlessSignInPlan::provider() const {
        return this->requestedProvider;
    }

    HeadlessSignInAction HeadlessSignInPlan::next(SignInState signInState,
                                                  const std::vector<std::string>& availableProviders,
                                                  bool linksShown) const {
        switch (signInState) {
            case SignInState::listingProviders:
                // The stored token is gone or refused: "stored" needs no list of providers to stop.
                if (this->requestedProvider.empty()) {
                    return HeadlessSignInAction::failNoStoredSignIn;
                }
                break;
            case SignInState::choosingProvider:
                if (this->requestedProvider.empty()) {
                    return HeadlessSignInAction::failNoStoredSignIn;
                }
                if (std::find(availableProviders.begin(), availableProviders.end(), this->requestedProvider) ==
                    availableProviders.end()) {
                    return HeadlessSignInAction::failProviderNotOffered;
                }
                if (this->requestedProvider == "telegram") {
                    return HeadlessSignInAction::startTelegram;
                }
                return HeadlessSignInAction::startBrowser;
            case SignInState::waitingForConfirmation:
                return linksShown ? HeadlessSignInAction::wait : HeadlessSignInAction::showLinks;
            case SignInState::signedIn:
                return HeadlessSignInAction::connect;
            case SignInState::failed:
                return HeadlessSignInAction::failSignIn;
            case SignInState::idle:
            case SignInState::refreshing:
            case SignInState::startingBrowser:
            case SignInState::startingTelegram:
            case SignInState::exchanging:
                break;
        }
        return HeadlessSignInAction::wait;
    }

}
