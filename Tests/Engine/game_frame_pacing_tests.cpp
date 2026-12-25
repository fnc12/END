// GameFramePacing with the frame pacer settings it is given (FramePacerSettingsMock): one test case per GameFramePacing
// function, a section per branch: the calls it makes (exactly these, no others) and what it answers. The logic tick
// rate must hold whatever the render frames per second limit is: the logic time scale stays on, so a render faster
// than its limit (or uncapped) does not speed the game up. The owner's playtest of END 0.1.6: a skirmish with the
// lobby's slider at 30 (render limit 30) and the tick rate 30 had the scale off and ran at the render's 60 FPS, twice
// the speed.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/FrameRateLimit.h"
#include "Common/GameFramePacing.h"

#include "FramePacerSettingsMock.h"

#include <vector>

namespace {
    using Call = FramePacerSettingsMock::Call;
    using GetFramesPerSecondLimitCall = FramePacerSettingsMock::GetFramesPerSecondLimitCall;
    using SetFramesPerSecondLimitCall = FramePacerSettingsMock::SetFramesPerSecondLimitCall;
    using SetLogicTimeScaleFpsCall = FramePacerSettingsMock::SetLogicTimeScaleFpsCall;
    using EnableLogicTimeScaleCall = FramePacerSettingsMock::EnableLogicTimeScaleCall;

    constexpr Int standardTickRate = LOGICFRAMES_PER_SECOND;
}

TEST_CASE("GameFramePacing", "[GameFramePacing]") {
    FramePacerSettingsMock framePacerSettingsMock;

    const GameFramePacing gameFramePacing(framePacerSettingsMock);

    REQUIRE(framePacerSettingsMock.calls.empty());
}

TEST_CASE("GameFramePacing", "[applyNewGame]") {
    FramePacerSettingsMock framePacerSettingsMock;
    GameFramePacing gameFramePacing(framePacerSettingsMock);

    SECTION("a skirmish with the tick rate at the render limit (tick 30, limit 30) keeps the scale on") {
        framePacerSettingsMock.framesPerSecondLimit = 30;

        const Int tickRate = gameFramePacing.applyNewGame(GAME_SKIRMISH, 30);

        REQUIRE(tickRate == 30);
        const std::vector<Call> expectedCalls = {GetFramesPerSecondLimitCall{},
                                                 SetLogicTimeScaleFpsCall{30},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }

    SECTION("a skirmish with the tick rate under the render limit (tick 30, limit 60) keeps the scale on") {
        framePacerSettingsMock.framesPerSecondLimit = 60;

        const Int tickRate = gameFramePacing.applyNewGame(GAME_SKIRMISH, 30);

        REQUIRE(tickRate == 30);
        const std::vector<Call> expectedCalls = {GetFramesPerSecondLimitCall{},
                                                 SetLogicTimeScaleFpsCall{30},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }

    SECTION("a skirmish with the tick rate over the render limit (tick 60, limit 30) raises the limit to the tick "
            "rate and keeps the scale on") {
        framePacerSettingsMock.framesPerSecondLimit = 30;

        const Int tickRate = gameFramePacing.applyNewGame(GAME_SKIRMISH, 60);

        REQUIRE(tickRate == 60);
        const std::vector<Call> expectedCalls = {GetFramesPerSecondLimitCall{},
                                                 SetFramesPerSecondLimitCall{60},
                                                 SetLogicTimeScaleFpsCall{60},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }

    SECTION("a skirmish with an uncapped render (tick 30) keeps the scale on") {
        framePacerSettingsMock.framesPerSecondLimit = RenderFpsPreset::UncappedFpsValue;

        const Int tickRate = gameFramePacing.applyNewGame(GAME_SKIRMISH, 30);

        REQUIRE(tickRate == 30);
        const std::vector<Call> expectedCalls = {GetFramesPerSecondLimitCall{},
                                                 SetLogicTimeScaleFpsCall{30},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }

    SECTION("a skirmish with no tick rate configured steps at the standard tick rate") {
        const Int skirmishTickRate = GENERATE(0, -5);
        framePacerSettingsMock.framesPerSecondLimit = 60;

        const Int tickRate = gameFramePacing.applyNewGame(GAME_SKIRMISH, skirmishTickRate);

        REQUIRE(tickRate == standardTickRate);
        const std::vector<Call> expectedCalls = {GetFramesPerSecondLimitCall{},
                                                 SetLogicTimeScaleFpsCall{standardTickRate},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }

    SECTION("every other game steps at the standard tick rate with the scale on, whatever the render limit and the "
            "skirmish tick rate") {
        const GameMode gameMode = GENERATE(GAME_SINGLE_PLAYER, GAME_LAN, GAME_REPLAY, GAME_SHELL, GAME_INTERNET);
        framePacerSettingsMock.framesPerSecondLimit = GENERATE(30, 60);

        const Int tickRate = gameFramePacing.applyNewGame(gameMode, 60);

        REQUIRE(tickRate == standardTickRate);
        const std::vector<Call> expectedCalls = {SetLogicTimeScaleFpsCall{standardTickRate},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }
}

TEST_CASE("GameFramePacing", "[applyClearedGame]") {
    FramePacerSettingsMock framePacerSettingsMock;
    GameFramePacing gameFramePacing(framePacerSettingsMock);

    SECTION("back to the standard tick rate and the configured render limit, the scale on") {
        const Int framesPerSecondLimit = GENERATE(30, 60);

        gameFramePacing.applyClearedGame(framesPerSecondLimit);

        const std::vector<Call> expectedCalls = {SetLogicTimeScaleFpsCall{standardTickRate},
                                                 SetFramesPerSecondLimitCall{framesPerSecondLimit},
                                                 EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }
}

TEST_CASE("GameFramePacing", "[applyLoadedGame]") {
    FramePacerSettingsMock framePacerSettingsMock;
    GameFramePacing gameFramePacing(framePacerSettingsMock);

    SECTION("the scale is on again, whatever the tick rate and the render limit the reset left") {
        framePacerSettingsMock.logicTimeScaleFps = GENERATE(30, 60);
        framePacerSettingsMock.framesPerSecondLimit = GENERATE(30, 60);

        gameFramePacing.applyLoadedGame();

        const std::vector<Call> expectedCalls = {EnableLogicTimeScaleCall{true}};
        REQUIRE(framePacerSettingsMock.calls == expectedCalls);
    }
}
