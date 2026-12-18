/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// END @feature fnc12 17/12/2026 A unit's prone stance (GameLogic/Module/ProneStanceUpdate.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/ProneStanceUpdate.h"

#include "Common/Player.h"
#include "Common/Upgrade.h"
#include "Common/Xfer.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Object.h"

//-------------------------------------------------------------------------------------------------
ProneStanceUpdateModuleData::ProneStanceUpdateModuleData() :
    specialPowerTemplate(nullptr), requiredUpgrade(nullptr), speedShare(0.5f), damageShare(0.5f) {}

//-------------------------------------------------------------------------------------------------
/*static*/ void ProneStanceUpdateModuleData::buildFieldParse(MultiIniFieldParse& multiIniFieldParse) {
    ModuleData::buildFieldParse(multiIniFieldParse);
    static const FieldParse dataFieldParse[] = {
        {"SpecialPowerTemplate",
         INI::parseSpecialPowerTemplate,
         nullptr,
         offsetof(ProneStanceUpdateModuleData, specialPowerTemplate)},
        {"RequiredUpgrade", INI::parseUpgradeTemplate, nullptr, offsetof(ProneStanceUpdateModuleData, requiredUpgrade)},
        {"SpeedShare", INI::parseReal, nullptr, offsetof(ProneStanceUpdateModuleData, speedShare)},
        {"DamageShare", INI::parseReal, nullptr, offsetof(ProneStanceUpdateModuleData, damageShare)},
        {nullptr, nullptr, nullptr, 0}};
    multiIniFieldParse.add(dataFieldParse);
}

//-------------------------------------------------------------------------------------------------
ProneStanceUpdate::ProneStanceUpdate(Thing* thing, const ModuleData* moduleData) :
    SpecialPowerUpdateModule(thing, moduleData), prone(FALSE) {
    setWakeFrame(getObject(), UPDATE_SLEEP_FOREVER);
}

//-------------------------------------------------------------------------------------------------
ProneStanceUpdate::~ProneStanceUpdate() {}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::isProne() const {
    return this->prone;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::canGoProne() const {
    const Object* proneObject = getObject();
    if (proneObject->getContainedBy() != nullptr || proneObject->isEffectivelyDead()) {
        return FALSE;
    }
    const UpgradeTemplate* requiredUpgrade = getProneStanceUpdateModuleData()->requiredUpgrade;
    if (requiredUpgrade == nullptr) {
        return TRUE;
    }
    const Player* controllingPlayer = proneObject->getControllingPlayer();
    return controllingPlayer != nullptr && controllingPlayer->hasUpgradeComplete(requiredUpgrade);
}

//-------------------------------------------------------------------------------------------------
const SpecialPowerTemplate* ProneStanceUpdate::getSpecialPowerTemplate() const {
    return getProneStanceUpdateModuleData()->specialPowerTemplate;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::initiateIntentToDoSpecialPower(const SpecialPowerTemplate* specialPowerTemplate,
                                                       const Object* targetObject,
                                                       const Coord3D* targetPosition,
                                                       const Waypoint* waypoint,
                                                       UnsignedInt commandOptions) {
    // Only the button of this stance (an object may have other special abilities).
    if (specialPowerTemplate == nullptr || specialPowerTemplate != this->getSpecialPowerTemplate()) {
        return FALSE;
    }
    if (this->prone) {
        this->standUp();
        return TRUE;
    }
    // A click of a player who has not got the upgrade (or a message made up) does nothing.
    if (!this->canGoProne()) {
        return FALSE;
    }
    this->goProne();
    return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::isSpecialAbility() const {
    // Not one: Object::findSpecialAbilityUpdate takes every special ability for a SpecialAbilityUpdate.
    return FALSE;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::isSpecialPower() const {
    return FALSE;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::isActive() const {
    return this->prone;
}

//-------------------------------------------------------------------------------------------------
SpecialPowerUpdateInterface* ProneStanceUpdate::getSpecialPowerUpdateInterface() {
    return this;
}

//-------------------------------------------------------------------------------------------------
CommandOption ProneStanceUpdate::getCommandOption() const {
    return static_cast<CommandOption>(0);
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::isPowerCurrentlyInUse(const CommandButton* commandButton) const {
    return FALSE;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::doesSpecialPowerHaveOverridableDestinationActive() const {
    return FALSE;
}

//-------------------------------------------------------------------------------------------------
Bool ProneStanceUpdate::doesSpecialPowerHaveOverridableDestination() const {
    return FALSE;
}

//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::setSpecialPowerOverridableDestination(const Coord3D* location) {}

//-------------------------------------------------------------------------------------------------
DisabledMaskType ProneStanceUpdate::getDisabledTypesToProcess() const {
    return DISABLEDMASK_ALL;
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime ProneStanceUpdate::update() {
    if (!this->prone) {
        return UPDATE_SLEEP_FOREVER;
    }
    // Into a building or a transport it goes standing, and it comes out standing.
    if (getObject()->getContainedBy() != nullptr) {
        this->standUp();
        return UPDATE_SLEEP_FOREVER;
    }
    // Each frame: the unit's locomotor set may have changed its current locomotor.
    this->capLocomotorSpeed(TRUE);
    return UPDATE_SLEEP_NONE;
}

//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::goProne() {
    Object* proneObject = getObject();
    this->prone = TRUE;
    proneObject->setModelConditionState(MODELCONDITION_PRONE);
    BodyModuleInterface* body = proneObject->getBodyModule();
    if (body != nullptr) {
        // Every damage the body takes is scaled by it (ActiveBody::attemptDamage), whatever its source.
        body->applyDamageScalar(getProneStanceUpdateModuleData()->damageShare);
    }
    this->capLocomotorSpeed(TRUE);
    setWakeFrame(proneObject, UPDATE_SLEEP_NONE);
}

//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::standUp() {
    Object* proneObject = getObject();
    this->prone = FALSE;
    proneObject->clearModelConditionState(MODELCONDITION_PRONE);
    BodyModuleInterface* body = proneObject->getBodyModule();
    const Real damageShare = getProneStanceUpdateModuleData()->damageShare;
    if (body != nullptr && damageShare > 0.0f) {
        body->applyDamageScalar(1.0f / damageShare);
    }
    this->capLocomotorSpeed(FALSE);
    setWakeFrame(proneObject, UPDATE_SLEEP_FOREVER);
}

//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::capLocomotorSpeed(Bool capped) {
    AIUpdateInterface* aiUpdate = getObject()->getAI();
    Locomotor* locomotor = aiUpdate != nullptr ? aiUpdate->getCurLocomotor() : nullptr;
    if (locomotor == nullptr) {
        return;
    }
    if (capped) {
        locomotor->capMaxSpeedAtShareOfTemplate(getProneStanceUpdateModuleData()->speedShare);
    } else {
        locomotor->removeMaxSpeedCap();
    }
}

//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::crc(Xfer* xfer) {
    SpecialPowerUpdateModule::crc(xfer);
    xfer->xferBool(&this->prone);
}

//-------------------------------------------------------------------------------------------------
// Version Info:
// 1: Initial version
//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::xfer(Xfer* xfer) {
    XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);
    SpecialPowerUpdateModule::xfer(xfer);
    xfer->xferBool(&this->prone);
}

//-------------------------------------------------------------------------------------------------
void ProneStanceUpdate::loadPostProcess() {
    SpecialPowerUpdateModule::loadPostProcess();
}
