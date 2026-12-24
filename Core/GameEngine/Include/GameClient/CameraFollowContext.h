#pragma once

#include "Common/GameType.h"
#include "GameClient/KeyDefs.h"  // the keys MetaEvent.h names
#include "GameClient/MetaEvent.h"

// What the camera follow (CameraFollow) reads and changes in the game client: the selection, the local player, the
// tactical view's camera lock and the command bar's hotkeys. All of it is client state: nothing here reaches the game
// logic, the network or a replay.
class CameraFollowContext {
  public:
    virtual ~CameraFollowContext() = default;

    // Whether a replay is playing (there the follow key keeps the replay's fast forward).
    virtual bool isInReplayGame() const = 0;

    // Whether a button the command bar shows has this key as its hotkey (HotKeyManager): the button keeps its key.
    virtual bool isCommandBarHotKeyShown(MappableKeyType key) const = 0;

    // The object of the first selected drawable (the one the command bar and the portrait show), INVALID_ID when
    // nothing is selected or the drawable has no object.
    virtual ObjectID getFirstSelectedObjectId() const = 0;

    // Whether the local player is observing (an observer or a defeated player: sees the whole map).
    virtual bool isLocalPlayerObserving() const = 0;

    // Whether the object exists and the local player controls it.
    virtual bool isControlledByLocalPlayer(ObjectID objectId) const = 0;

    // Whether the object exists and its drawable is selected.
    virtual bool isSelected(ObjectID objectId) const = 0;

    // Whether the object exists and is not dead (Object::isEffectivelyDead).
    virtual bool isAlive(ObjectID objectId) const = 0;

    // The object the camera follows because of the follow key, INVALID_ID when it follows none (a camera lock set by
    // a script is not this follow).
    virtual ObjectID getFollowedObjectId() const = 0;

    // Locks the tactical view's camera on the object as the follow key's lock (View::userSetCameraLock).
    virtual void followObject(ObjectID objectId) = 0;

    // Frees the tactical view's camera from its lock.
    virtual void stopFollowing() = 0;
};
