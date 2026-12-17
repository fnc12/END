// GeneralsX @bugfix fnc12 11/12/2026 The "keep this resolution?" dialog counts down and then reverts
// (Core/GameEngine/Include/GameClient/ResolutionConfirmation.h).
#include <catch2/catch_all.hpp>

#include <chrono>

#include "GameClient/ResolutionConfirmation.h"

using namespace std::chrono_literals;

TEST_CASE("ResolutionConfirmation: counts the whole seconds down and expires at the timeout") {
    const std::chrono::steady_clock::time_point start{100s};
    ResolutionConfirmation resolutionConfirmation(15s);
    CHECK_FALSE(resolutionConfirmation.running());
    CHECK_FALSE(resolutionConfirmation.expired(start + 60s));

    resolutionConfirmation.start(start);
    CHECK(resolutionConfirmation.running());
    CHECK(resolutionConfirmation.secondsLeft(start) == 15);
    CHECK(resolutionConfirmation.secondsLeft(start + 100ms) == 15);
    CHECK(resolutionConfirmation.secondsLeft(start + 1s) == 14);
    CHECK(resolutionConfirmation.secondsLeft(start + 14500ms) == 1);
    CHECK_FALSE(resolutionConfirmation.expired(start + 14999ms));
    CHECK(resolutionConfirmation.expired(start + 15s));
    CHECK(resolutionConfirmation.secondsLeft(start + 15s) == 0);
    CHECK(resolutionConfirmation.secondsLeft(start + 20s) == 0);
}

TEST_CASE("ResolutionConfirmation: an answer stops it") {
    const std::chrono::steady_clock::time_point start{100s};
    ResolutionConfirmation resolutionConfirmation(15s);
    resolutionConfirmation.start(start);
    resolutionConfirmation.stop();
    CHECK_FALSE(resolutionConfirmation.running());
    CHECK_FALSE(resolutionConfirmation.expired(start + 60s));
    CHECK(resolutionConfirmation.secondsLeft(start) == 0);
}
