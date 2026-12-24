#pragma once

#include "GameClient/CameraFollowContext.h"

// The follow key (MSG_META_TOGGLE_CAMERA_FOLLOW, F by default): the camera follows the selected unit with the view's
// own camera lock (the one the scripts' CAMERA_FOLLOW_NAMED use), until the key is pressed again, the player moves the
// camera (View's user moves break the lock), the unit is deselected or dies. Only the local player's camera moves:
// no message reaches the game logic.
class CameraFollow {
  public:
    explicit CameraFollow(CameraFollowContext& cameraFollowContext);

    // Whether the key, bound to the follow, starts it: not in a replay (the key fast-forwards there) and not when a
    // button the command bar shows has the same hotkey (the button keeps its key, as in the original game).
    bool takesKey(MappableKeyType key) const;

    // The key was pressed: follows the first selected unit, or stops following when it is the followed one or
    // nothing to follow is selected. Only the local player's units, or any unit when the local player observes
    // (following an enemy would show where it goes in the fog of war).
    void toggle();

    // Every client frame: stops following once the followed unit is no longer selected or dies.
    void update();

  private:
    ObjectID getFollowableSelectedObjectId() const;

    CameraFollowContext& cameraFollowContext;
};
