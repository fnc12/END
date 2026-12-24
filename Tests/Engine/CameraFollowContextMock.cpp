#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "CameraFollowContextMock.h"

bool CameraFollowContextMock::isInReplayGame() const {
    this->calls.push_back(IsInReplayGameCall{});
    return this->isInReplayGameResult;
}

bool CameraFollowContextMock::isCommandBarHotKeyShown(MappableKeyType key) const {
    this->calls.push_back(IsCommandBarHotKeyShownCall{key});
    return this->isCommandBarHotKeyShownResult;
}

ObjectID CameraFollowContextMock::getFirstSelectedObjectId() const {
    this->calls.push_back(GetFirstSelectedObjectIdCall{});
    return this->firstSelectedObjectId;
}

bool CameraFollowContextMock::isLocalPlayerObserving() const {
    this->calls.push_back(IsLocalPlayerObservingCall{});
    return this->isLocalPlayerObservingResult;
}

bool CameraFollowContextMock::isControlledByLocalPlayer(ObjectID objectId) const {
    this->calls.push_back(IsControlledByLocalPlayerCall{objectId});
    return this->isControlledByLocalPlayerResult;
}

bool CameraFollowContextMock::isSelected(ObjectID objectId) const {
    this->calls.push_back(IsSelectedCall{objectId});
    return this->isSelectedResult;
}

bool CameraFollowContextMock::isAlive(ObjectID objectId) const {
    this->calls.push_back(IsAliveCall{objectId});
    return this->isAliveResult;
}

ObjectID CameraFollowContextMock::getFollowedObjectId() const {
    this->calls.push_back(GetFollowedObjectIdCall{});
    return this->followedObjectId;
}

void CameraFollowContextMock::followObject(ObjectID objectId) {
    this->calls.push_back(FollowObjectCall{objectId});
}

void CameraFollowContextMock::stopFollowing() {
    this->calls.push_back(StopFollowingCall{});
}
