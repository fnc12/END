// Esc skips the cinematic of a campaign mission (Core/GameEngine/Include/GameClient/CinematicSkip.h): the owner,
// 01.01.2027, after a player asked how to skip the story; in a cinematic Esc opened the pause menu.
#include <catch2/catch_all.hpp>

#include "CinematicSceneMock.h"
#include "GameClient/CinematicSkip.h"

using Call = CinematicSceneMock::Call;
using IsPlayingCall = CinematicSceneMock::IsPlayingCall;
using StopSpeechCall = CinematicSceneMock::StopSpeechCall;

TEST_CASE("CinematicSkip", "[skip]") {
    CinematicSceneMock cinematicSceneMock;
    CinematicSkip cinematicSkip(cinematicSceneMock);
    SECTION("no cinematic: nothing, Esc does what it did") {
        REQUIRE_FALSE(cinematicSkip.skip());
        REQUIRE_FALSE(cinematicSkip.isSkipping());
        REQUIRE(cinematicSceneMock.calls == std::vector<Call>{IsPlayingCall{}});
    }
    SECTION("a cinematic plays: it is skipped, its speech stops") {
        cinematicSceneMock.playing = true;
        REQUIRE(cinematicSkip.skip());
        REQUIRE(cinematicSkip.isSkipping());
        REQUIRE(cinematicSceneMock.calls == std::vector<Call>{IsPlayingCall{}, StopSpeechCall{}});
    }
    SECTION("skipped already: the next Esc is not the skip's (the pause menu)") {
        cinematicSceneMock.playing = true;
        cinematicSkip.skip();
        cinematicSceneMock.calls.clear();
        REQUIRE_FALSE(cinematicSkip.skip());
        REQUIRE(cinematicSkip.isSkipping());
        REQUIRE(cinematicSceneMock.calls.empty());
    }
}

TEST_CASE("CinematicSkip", "[update]") {
    CinematicSceneMock cinematicSceneMock;
    CinematicSkip cinematicSkip(cinematicSceneMock);
    SECTION("not skipping: nothing, even in a cinematic") {
        cinematicSceneMock.playing = true;
        cinematicSkip.update();
        REQUIRE_FALSE(cinematicSkip.isSkipping());
        REQUIRE(cinematicSceneMock.calls.empty());
    }
    SECTION("skipping while the cinematic plays: the speech of the frame stops, the skip goes on") {
        cinematicSceneMock.playing = true;
        cinematicSkip.skip();
        cinematicSceneMock.calls.clear();
        const int frames = GENERATE(1, 3);
        for (int frame = 0; frame < frames; ++frame) {
            cinematicSkip.update();
        }
        REQUIRE(cinematicSkip.isSkipping());
        std::vector<Call> expectedCalls;
        for (int frame = 0; frame < frames; ++frame) {
            expectedCalls.push_back(IsPlayingCall{});
            expectedCalls.push_back(StopSpeechCall{});
        }
        REQUIRE(cinematicSceneMock.calls == expectedCalls);
    }
    SECTION("the cinematic is over: the skip ends, the mission's speech plays") {
        cinematicSceneMock.playing = true;
        cinematicSkip.skip();
        cinematicSceneMock.playing = false;
        cinematicSceneMock.calls.clear();
        cinematicSkip.update();
        REQUIRE_FALSE(cinematicSkip.isSkipping());
        REQUIRE(cinematicSceneMock.calls == std::vector<Call>{IsPlayingCall{}});
        SECTION("a later cinematic is skipped again with Esc") {
            cinematicSceneMock.playing = true;
            cinematicSceneMock.calls.clear();
            REQUIRE(cinematicSkip.skip());
            REQUIRE(cinematicSceneMock.calls == std::vector<Call>{IsPlayingCall{}, StopSpeechCall{}});
        }
    }
}

TEST_CASE("CinematicSkip", "[isSkipping]") {
    CinematicSceneMock cinematicSceneMock;
    const CinematicSkip cinematicSkip(cinematicSceneMock);
    REQUIRE_FALSE(cinematicSkip.isSkipping());
    REQUIRE(cinematicSceneMock.calls.empty());
}
