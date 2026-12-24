#pragma once

#include "GameClient/CameraFollowContext.h"

#include <variant>
#include <vector>

// CameraFollowContext for the tests: records every call in `calls` (the arguments copied) and answers with the
// values of its public fields. No view, selection or player is touched.
class CameraFollowContextMock final : public CameraFollowContext {
  public:
    struct IsInReplayGameCall {
        bool operator==(const IsInReplayGameCall&) const = default;
    };

    struct IsCommandBarHotKeyShownCall {
        MappableKeyType key;

        bool operator==(const IsCommandBarHotKeyShownCall&) const = default;
    };

    struct GetFirstSelectedObjectIdCall {
        bool operator==(const GetFirstSelectedObjectIdCall&) const = default;
    };

    struct IsLocalPlayerObservingCall {
        bool operator==(const IsLocalPlayerObservingCall&) const = default;
    };

    struct IsControlledByLocalPlayerCall {
        ObjectID objectId;

        bool operator==(const IsControlledByLocalPlayerCall&) const = default;
    };

    struct IsSelectedCall {
        ObjectID objectId;

        bool operator==(const IsSelectedCall&) const = default;
    };

    struct IsAliveCall {
        ObjectID objectId;

        bool operator==(const IsAliveCall&) const = default;
    };

    struct GetFollowedObjectIdCall {
        bool operator==(const GetFollowedObjectIdCall&) const = default;
    };

    struct FollowObjectCall {
        ObjectID objectId;

        bool operator==(const FollowObjectCall&) const = default;
    };

    struct StopFollowingCall {
        bool operator==(const StopFollowingCall&) const = default;
    };

    using Call = std::variant<IsInReplayGameCall,
                              IsCommandBarHotKeyShownCall,
                              GetFirstSelectedObjectIdCall,
                              IsLocalPlayerObservingCall,
                              IsControlledByLocalPlayerCall,
                              IsSelectedCall,
                              IsAliveCall,
                              GetFollowedObjectIdCall,
                              FollowObjectCall,
                              StopFollowingCall>;

    // The calls in the order they were made; the const methods (as the interface's) record too.
    mutable std::vector<Call> calls;

    // What the methods answer.
    bool isInReplayGameResult = false;
    bool isCommandBarHotKeyShownResult = false;
    ObjectID firstSelectedObjectId = INVALID_ID;
    bool isLocalPlayerObservingResult = false;
    bool isControlledByLocalPlayerResult = true;
    bool isSelectedResult = true;
    bool isAliveResult = true;
    ObjectID followedObjectId = INVALID_ID;

    bool isInReplayGame() const override;
    bool isCommandBarHotKeyShown(MappableKeyType key) const override;
    ObjectID getFirstSelectedObjectId() const override;
    bool isLocalPlayerObserving() const override;
    bool isControlledByLocalPlayer(ObjectID objectId) const override;
    bool isSelected(ObjectID objectId) const override;
    bool isAlive(ObjectID objectId) const override;
    ObjectID getFollowedObjectId() const override;
    void followObject(ObjectID objectId) override;
    void stopFollowing() override;
};
