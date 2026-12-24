#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/CameraFollowContextImpl.h"

#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameClient/Drawable.h"
#include "GameClient/HotKey.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Keyboard.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

bool CameraFollowContextImpl::isInReplayGame() const {
    return TheGameLogic->isInReplayGame();
}

bool CameraFollowContextImpl::isCommandBarHotKeyShown(MappableKeyType key) const {
    if (TheHotKeyManager == nullptr || TheKeyboard == nullptr) {
        return false;
    }
    // The key as HotKeyTranslator gives it to the hotkeys: its printable character without modifiers.
    UnicodeString printableKey;
    printableKey.concat(TheKeyboard->getPrintableKey(static_cast<KeyDefType>(key), 0));
    AsciiString hotKey;
    hotKey.translate(printableKey);
    return TheHotKeyManager->isHotKeyShown(hotKey);
}

ObjectID CameraFollowContextImpl::getFirstSelectedObjectId() const {
    if (Drawable* selectedDrawable = TheInGameUI->getFirstSelectedDrawable()) {
        if (const Object* selectedObject = selectedDrawable->getObject()) {
            return selectedObject->getID();
        }
    }
    return INVALID_ID;
}

bool CameraFollowContextImpl::isLocalPlayerObserving() const {
    return !ThePlayerList->getLocalPlayer()->isPlayerActive();
}

bool CameraFollowContextImpl::isControlledByLocalPlayer(ObjectID objectId) const {
    if (const Object* object = TheGameLogic->findObjectByID(objectId)) {
        return object->getControllingPlayer() == ThePlayerList->getLocalPlayer();
    }
    return false;
}

bool CameraFollowContextImpl::isSelected(ObjectID objectId) const {
    if (const Object* object = TheGameLogic->findObjectByID(objectId)) {
        if (const Drawable* drawable = object->getDrawable()) {
            return drawable->isSelected();
        }
    }
    return false;
}

bool CameraFollowContextImpl::isAlive(ObjectID objectId) const {
    if (const Object* object = TheGameLogic->findObjectByID(objectId)) {
        return !object->isEffectivelyDead();
    }
    return false;
}

ObjectID CameraFollowContextImpl::getFollowedObjectId() const {
    // Called every client frame, also before the tactical view is made.
    if (TheTacticalView != nullptr && TheTacticalView->isCameraLockFollowingSelection()) {
        return TheTacticalView->getCameraLock();
    }
    return INVALID_ID;
}

void CameraFollowContextImpl::followObject(ObjectID objectId) {
    TheTacticalView->userFollowObject(objectId);
}

void CameraFollowContextImpl::stopFollowing() {
    TheTacticalView->userSetCameraLock(INVALID_ID);
    TheTacticalView->userSetCameraLockDrawable(nullptr);
}
