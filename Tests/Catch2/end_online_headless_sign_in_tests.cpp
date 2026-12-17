// GeneralsX @feature fnc12 12/12/2026 END online: how a game without a window signs in (the bot host's -lanTestSignIn,
// end_online::HeadlessSignInPlan), without a network.
#include <catch2/catch_all.hpp>

#include "end_online/headless_sign_in_plan.h"

using namespace end_online;

namespace {
    const std::vector<std::string> allProviders = {"telegram", "apple", "google"};
}

TEST_CASE("headless sign-in: the modes") {
    CHECK(HeadlessSignInPlan("stored").valid());
    CHECK(HeadlessSignInPlan("stored").provider().empty());
    CHECK(HeadlessSignInPlan("telegram").provider() == "telegram");
    CHECK(HeadlessSignInPlan("google").provider() == "google");
    CHECK(HeadlessSignInPlan("apple").valid());
    CHECK_FALSE(HeadlessSignInPlan("").valid());
    CHECK_FALSE(HeadlessSignInPlan("development").valid());
    CHECK_FALSE(HeadlessSignInPlan("Telegram").valid());
}

TEST_CASE("headless sign-in: a stored token that works signs in without a person") {
    const HeadlessSignInPlan plan("stored");
    CHECK(plan.next(SignInState::refreshing, {}, false) == HeadlessSignInAction::wait);
    CHECK(plan.next(SignInState::signedIn, {}, false) == HeadlessSignInAction::connect);
    // The flow's own failure (no server, a bad answer) stops the bot with its text.
    CHECK(plan.next(SignInState::failed, {}, false) == HeadlessSignInAction::failSignIn);
}

TEST_CASE("headless sign-in: only the stored token allowed, and none the server takes: stop") {
    const HeadlessSignInPlan plan("stored");
    // At once when the flow goes on to ask for the providers (a server that lists none fails that step).
    CHECK(plan.next(SignInState::listingProviders, {}, false) == HeadlessSignInAction::failNoStoredSignIn);
    CHECK(plan.next(SignInState::choosingProvider, allProviders, false) == HeadlessSignInAction::failNoStoredSignIn);
    CHECK(HeadlessSignInPlan("telegram").next(SignInState::listingProviders, {}, false) == HeadlessSignInAction::wait);
}

TEST_CASE("headless sign-in: a new login of the provider asked for, its links printed once") {
    const HeadlessSignInPlan telegram("telegram");
    CHECK(telegram.next(SignInState::choosingProvider, allProviders, false) == HeadlessSignInAction::startTelegram);
    CHECK(telegram.next(SignInState::startingTelegram, allProviders, false) == HeadlessSignInAction::wait);
    CHECK(telegram.next(SignInState::waitingForConfirmation, allProviders, false) == HeadlessSignInAction::showLinks);
    CHECK(telegram.next(SignInState::waitingForConfirmation, allProviders, true) == HeadlessSignInAction::wait);
    CHECK(telegram.next(SignInState::exchanging, allProviders, true) == HeadlessSignInAction::wait);
    CHECK(telegram.next(SignInState::signedIn, allProviders, true) == HeadlessSignInAction::connect);

    const HeadlessSignInPlan google("google");
    CHECK(google.next(SignInState::choosingProvider, allProviders, false) == HeadlessSignInAction::startBrowser);
    CHECK(google.next(SignInState::startingBrowser, allProviders, false) == HeadlessSignInAction::wait);
    CHECK(google.next(SignInState::waitingForConfirmation, allProviders, false) == HeadlessSignInAction::showLinks);
}

TEST_CASE("headless sign-in: a provider the server does not offer") {
    CHECK(HeadlessSignInPlan("apple").next(SignInState::choosingProvider, {"telegram"}, false) ==
          HeadlessSignInAction::failProviderNotOffered);
    CHECK(HeadlessSignInPlan("telegram").next(SignInState::choosingProvider, {"telegram"}, false) ==
          HeadlessSignInAction::startTelegram);
}
