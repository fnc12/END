#pragma once

#include "GameClient/CameraFollowContext.h"

// The game client's state for the camera follow: the selection (TheInGameUI), the local player (ThePlayerList), the
// objects (TheGameLogic), the tactical view's camera lock (TheTacticalView) and the command bar's hotkeys
// (TheHotKeyManager), read at every call.
class CameraFollowContextImpl final : public CameraFollowContext {
  public:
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
