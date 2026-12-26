/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/RallyPointTargetImpl.h"

#include "Common/ActionManager.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Object.h"

RallyPointTargetImpl::RallyPointTargetImpl(Object* targetObject, Object& rallyingObject) :
    targetObject(targetObject), rallyingObject(rallyingObject) {}

bool RallyPointTargetImpl::exists() const {
    return this->targetObject != nullptr && !this->targetObject->isEffectivelyDead();
}

ObjectID RallyPointTargetImpl::getID() const {
    return this->targetObject ? this->targetObject->getID() : INVALID_ID;
}

Coord3D RallyPointTargetImpl::getPosition() const {
    if (this->targetObject == nullptr) {
        return Coord3D{0.0f, 0.0f, 0.0f};
    }
    return *this->targetObject->getPosition();
}

bool RallyPointTargetImpl::isStructure() const {
    return this->targetObject != nullptr && this->targetObject->isKindOf(KINDOF_STRUCTURE);
}

bool RallyPointTargetImpl::isRallyingObject() const {
    return this->targetObject == &this->rallyingObject;
}

bool RallyPointTargetImpl::isEnemyOfRallyingObject() const {
    return this->targetObject != nullptr && this->rallyingObject.getRelationship(this->targetObject) == ENEMIES;
}

bool RallyPointTargetImpl::hasContain() const {
    return this->targetObject != nullptr && this->targetObject->getContain() != nullptr;
}

bool RallyPointTargetImpl::canBeEnteredByRallyingObject() const {
    return TheActionManager->canEnterObject(&this->rallyingObject, this->targetObject, CMD_FROM_PLAYER, CHECK_CAPACITY);
}

bool RallyPointTargetImpl::canBeAttackedByRallyingObject() const {
    const CanAttackResult result = TheActionManager->getCanAttackObject(&this->rallyingObject,
                                                                        this->targetObject,
                                                                        CMD_FROM_PLAYER,
                                                                        ATTACK_NEW_TARGET);
    return result == ATTACKRESULT_POSSIBLE || result == ATTACKRESULT_POSSIBLE_AFTER_MOVING;
}

Int RallyPointTargetImpl::getContainMax() const {
    if (ContainModuleInterface* contain = this->targetObject ? this->targetObject->getContain() : nullptr) {
        return contain->getContainMax();
    }
    return 0;
}

Int RallyPointTargetImpl::getSlotsInUse() const {
    if (ContainModuleInterface* contain = this->targetObject ? this->targetObject->getContain() : nullptr) {
        return static_cast<Int>(contain->getContainCount()) + contain->getExtraSlotsInUse();
    }
    return 0;
}

Int RallyPointTargetImpl::getSlotsWantedByObjectsWantingToEnter() const {
    if (ContainModuleInterface* contain = this->targetObject ? this->targetObject->getContain() : nullptr) {
        return contain->getSlotsWantedByObjectsWantingToEnter();
    }
    return 0;
}

Int RallyPointTargetImpl::getSlotsOfRallyingObject() const {
    if (ContainModuleInterface* contain = this->targetObject ? this->targetObject->getContain() : nullptr) {
        return contain->getSlotsTakenBy(this->rallyingObject);
    }
    return 0;
}
