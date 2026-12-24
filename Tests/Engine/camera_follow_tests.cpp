// CameraFollow with the client state it is given (CameraFollowContextMock): one test case per CameraFollow function, a
// section per branch: the calls it makes (exactly these, no others) and what it answers. The follow key (F): whether
// it gives way to the replay's fast forward or a command bar button, what it follows or stops, and the follow's end
// when its unit is deselected or dies.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameClient/CameraFollow.h"

#include "CameraFollowContextMock.h"

#include <vector>

namespace {
    using Call = CameraFollowContextMock::Call;
    using IsInReplayGameCall = CameraFollowContextMock::IsInReplayGameCall;
    using IsCommandBarHotKeyShownCall = CameraFollowContextMock::IsCommandBarHotKeyShownCall;
    using GetFirstSelectedObjectIdCall = CameraFollowContextMock::GetFirstSelectedObjectIdCall;
    using IsLocalPlayerObservingCall = CameraFollowContextMock::IsLocalPlayerObservingCall;
    using IsControlledByLocalPlayerCall = CameraFollowContextMock::IsControlledByLocalPlayerCall;
    using IsSelectedCall = CameraFollowContextMock::IsSelectedCall;
    using IsAliveCall = CameraFollowContextMock::IsAliveCall;
    using GetFollowedObjectIdCall = CameraFollowContextMock::GetFollowedObjectIdCall;
    using FollowObjectCall = CameraFollowContextMock::FollowObjectCall;
    using StopFollowingCall = CameraFollowContextMock::StopFollowingCall;

    constexpr ObjectID tankObjectId = static_cast<ObjectID>(7);
    constexpr ObjectID rangerObjectId = static_cast<ObjectID>(12);
}

TEST_CASE("CameraFollow", "[CameraFollow]") {
    CameraFollowContextMock cameraFollowContextMock;

    const CameraFollow cameraFollow(cameraFollowContextMock);

    REQUIRE(cameraFollowContextMock.calls.empty());
}

TEST_CASE("CameraFollow", "[takesKey]") {
    CameraFollowContextMock cameraFollowContextMock;
    const CameraFollow cameraFollow(cameraFollowContextMock);

    SECTION("in a replay the key gives way to the fast forward") {
        cameraFollowContextMock.isInReplayGameResult = true;

        const bool takesKey = cameraFollow.takesKey(MK_F);

        REQUIRE_FALSE(takesKey);
        const std::vector<Call> expectedCalls = {IsInReplayGameCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("in a game the key gives way to a shown command bar button with the same hotkey") {
        cameraFollowContextMock.isCommandBarHotKeyShownResult = true;

        const bool takesKey = cameraFollow.takesKey(MK_F);

        REQUIRE_FALSE(takesKey);
        const std::vector<Call> expectedCalls = {IsInReplayGameCall{}, IsCommandBarHotKeyShownCall{MK_F}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("in a game with no shown button on the key the follow takes it") {
        const MappableKeyType key = GENERATE(MK_F, MK_L);

        const bool takesKey = cameraFollow.takesKey(key);

        REQUIRE(takesKey);
        const std::vector<Call> expectedCalls = {IsInReplayGameCall{}, IsCommandBarHotKeyShownCall{key}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }
}

TEST_CASE("CameraFollow", "[toggle]") {
    CameraFollowContextMock cameraFollowContextMock;
    CameraFollow cameraFollow(cameraFollowContextMock);

    SECTION("nothing selected and nothing followed: nothing changes") {
        cameraFollow.toggle();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{}, GetFirstSelectedObjectIdCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("nothing selected while following: the follow stops") {
        cameraFollowContextMock.followedObjectId = tankObjectId;

        cameraFollow.toggle();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 GetFirstSelectedObjectIdCall{},
                                                 StopFollowingCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("an own unit selected: the camera follows it") {
        cameraFollowContextMock.firstSelectedObjectId = tankObjectId;

        cameraFollow.toggle();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 GetFirstSelectedObjectIdCall{},
                                                 IsLocalPlayerObservingCall{},
                                                 IsControlledByLocalPlayerCall{tankObjectId},
                                                 FollowObjectCall{tankObjectId}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("the followed unit selected: the second press stops the follow") {
        cameraFollowContextMock.firstSelectedObjectId = tankObjectId;
        cameraFollowContextMock.followedObjectId = tankObjectId;

        cameraFollow.toggle();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 GetFirstSelectedObjectIdCall{},
                                                 IsLocalPlayerObservingCall{},
                                                 IsControlledByLocalPlayerCall{tankObjectId},
                                                 StopFollowingCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("another own unit selected while following: the camera follows the new one") {
        cameraFollowContextMock.firstSelectedObjectId = rangerObjectId;
        cameraFollowContextMock.followedObjectId = tankObjectId;

        cameraFollow.toggle();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 GetFirstSelectedObjectIdCall{},
                                                 IsLocalPlayerObservingCall{},
                                                 IsControlledByLocalPlayerCall{rangerObjectId},
                                                 FollowObjectCall{rangerObjectId}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("an enemy unit selected by a player: not followed (it would show the enemy in the fog of war)") {
        cameraFollowContextMock.firstSelectedObjectId = tankObjectId;
        cameraFollowContextMock.isControlledByLocalPlayerResult = false;

        SECTION("nothing followed: nothing changes") {
            cameraFollow.toggle();

            const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                     GetFirstSelectedObjectIdCall{},
                                                     IsLocalPlayerObservingCall{},
                                                     IsControlledByLocalPlayerCall{tankObjectId}};
            REQUIRE(cameraFollowContextMock.calls == expectedCalls);
        }

        SECTION("an own unit followed: the follow stops") {
            cameraFollowContextMock.followedObjectId = rangerObjectId;

            cameraFollow.toggle();

            const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                     GetFirstSelectedObjectIdCall{},
                                                     IsLocalPlayerObservingCall{},
                                                     IsControlledByLocalPlayerCall{tankObjectId},
                                                     StopFollowingCall{}};
            REQUIRE(cameraFollowContextMock.calls == expectedCalls);
        }
    }

    SECTION("an observer follows any selected unit (an observer sees the whole map)") {
        cameraFollowContextMock.firstSelectedObjectId = tankObjectId;
        cameraFollowContextMock.isLocalPlayerObservingResult = true;
        cameraFollowContextMock.isControlledByLocalPlayerResult = false;

        cameraFollow.toggle();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 GetFirstSelectedObjectIdCall{},
                                                 IsLocalPlayerObservingCall{},
                                                 FollowObjectCall{tankObjectId}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }
}

TEST_CASE("CameraFollow", "[update]") {
    CameraFollowContextMock cameraFollowContextMock;
    CameraFollow cameraFollow(cameraFollowContextMock);

    SECTION("nothing followed: nothing is asked or changed") {
        cameraFollow.update();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("the followed unit selected and alive: the follow goes on") {
        cameraFollowContextMock.followedObjectId = tankObjectId;

        cameraFollow.update();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 IsSelectedCall{tankObjectId},
                                                 IsAliveCall{tankObjectId}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("the followed unit deselected: the follow stops") {
        cameraFollowContextMock.followedObjectId = tankObjectId;
        cameraFollowContextMock.isSelectedResult = false;

        cameraFollow.update();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 IsSelectedCall{tankObjectId},
                                                 StopFollowingCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }

    SECTION("the followed unit died while still selected: the follow stops") {
        cameraFollowContextMock.followedObjectId = tankObjectId;
        cameraFollowContextMock.isAliveResult = false;

        cameraFollow.update();

        const std::vector<Call> expectedCalls = {GetFollowedObjectIdCall{},
                                                 IsSelectedCall{tankObjectId},
                                                 IsAliveCall{tankObjectId},
                                                 StopFollowingCall{}};
        REQUIRE(cameraFollowContextMock.calls == expectedCalls);
    }
}
