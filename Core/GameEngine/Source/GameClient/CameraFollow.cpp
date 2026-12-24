#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/CameraFollow.h"

CameraFollow::CameraFollow(CameraFollowContext& cameraFollowContext) : cameraFollowContext(cameraFollowContext) {}

bool CameraFollow::takesKey(MappableKeyType key) const {
    if (this->cameraFollowContext.isInReplayGame()) {
        return false;
    }
    return !this->cameraFollowContext.isCommandBarHotKeyShown(key);
}

void CameraFollow::toggle() {
    const ObjectID followedObjectId = this->cameraFollowContext.getFollowedObjectId();
    const ObjectID selectedObjectId = this->getFollowableSelectedObjectId();
    if (selectedObjectId == INVALID_ID || selectedObjectId == followedObjectId) {
        if (followedObjectId != INVALID_ID) {
            this->cameraFollowContext.stopFollowing();
        }
        return;
    }
    this->cameraFollowContext.followObject(selectedObjectId);
}

void CameraFollow::update() {
    const ObjectID followedObjectId = this->cameraFollowContext.getFollowedObjectId();
    if (followedObjectId == INVALID_ID) {
        return;
    }
    if (!this->cameraFollowContext.isSelected(followedObjectId) ||
        !this->cameraFollowContext.isAlive(followedObjectId)) {
        this->cameraFollowContext.stopFollowing();
    }
}

ObjectID CameraFollow::getFollowableSelectedObjectId() const {
    const ObjectID selectedObjectId = this->cameraFollowContext.getFirstSelectedObjectId();
    if (selectedObjectId == INVALID_ID) {
        return INVALID_ID;
    }
    if (this->cameraFollowContext.isLocalPlayerObserving() ||
        this->cameraFollowContext.isControlledByLocalPlayer(selectedObjectId)) {
        return selectedObjectId;
    }
    return INVALID_ID;
}
