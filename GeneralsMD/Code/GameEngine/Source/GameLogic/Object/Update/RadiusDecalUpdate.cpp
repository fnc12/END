/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: RadiusDecalUpdate.cpp ///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/RandomValue.h"
#include "Common/Xfer.h"
#include "GameClient/Drawable.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/RadiusDecalUpdate.h"
#include "GameLogic/Object.h"

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
RadiusDecalUpdate::RadiusDecalUpdate(Thing* thing, const ModuleData* moduleData) : UpdateModule(thing, moduleData) {
    m_deliveryDecal.clear();
    m_killWhenNoLongerAttacking = false;
    // A decal all the time: the first update makes it (the object has its position then).
    setWakeFrame(getObject(), showsDecalAllTheTime() ? UPDATE_SLEEP_NONE : UPDATE_SLEEP_FOREVER);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
RadiusDecalUpdate::~RadiusDecalUpdate() {
    m_deliveryDecal.clear();
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void RadiusDecalUpdate::createRadiusDecal(const RadiusDecalTemplate& radiusDecalTemplate,
                                          Real radius,
                                          const Coord3D& pos) {
    m_deliveryDecal.clear();
    radiusDecalTemplate.createRadiusDecal(pos, radius, getObject()->getControllingPlayer(), m_deliveryDecal);
    setWakeFrame(getObject(), m_deliveryDecal.isEmpty() ? UPDATE_SLEEP_FOREVER : UPDATE_SLEEP_NONE);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void RadiusDecalUpdate::killRadiusDecal() {
    m_deliveryDecal.clear();
    setWakeFrame(getObject(), UPDATE_SLEEP_FOREVER);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
UpdateSleepTime RadiusDecalUpdate::update() {
    if (m_killWhenNoLongerAttacking && !getObject()->testStatus(OBJECT_STATUS_IS_ATTACKING)) {
        m_deliveryDecal.clear();
        return UPDATE_SLEEP_FOREVER;
    }

    if (showsDecalAllTheTime() && m_deliveryDecal.isEmpty()) {
        // The first update, or the first after a load (a decal is not saved: RadiusDecal::xferRadiusDecal).
        const RadiusDecalUpdateModuleData* data = getRadiusDecalUpdateModuleData();
        createRadiusDecal(data->shownDecalTemplate, data->shownDecalRadius, *getObject()->getPosition());
    }
    if (showsDecalAllTheTime()) {
        // The decal around the object is the object's own, as EA's terrain decal of a W3DModelDraw: hidden while the
        // local player does not see the object (its drawable hidden under the shroud or the fog), shown again when he
        // does. Only the client's drawing changes: no logic reads it, the CRC stays.
        bool hiddenByShroud = false;
        if (Drawable* drawable = getObject()->getDrawable()) {
            hiddenByShroud = drawable->getFullyObscuredByShroud();
        }
        m_deliveryDecal.setHiddenByShroud(hiddenByShroud);
    }

    m_deliveryDecal.update();
    return UPDATE_SLEEP_NONE;
}

//-------------------------------------------------------------------------------------------------
bool RadiusDecalUpdate::showsDecalAllTheTime() const {
    return getRadiusDecalUpdateModuleData()->shownDecalRadius > 0.0f;
}

//-------------------------------------------------------------------------------------------------
Real RadiusDecalUpdate::getShownDecalRadius() const {
    if (!showsDecalAllTheTime() || m_deliveryDecal.isEmpty()) {
        return 0.0f;
    }
    return getRadiusDecalUpdateModuleData()->shownDecalRadius;
}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void RadiusDecalUpdate::crc(Xfer* xfer) {

    // extend base class
    UpdateModule::crc(xfer);
}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version */
// ------------------------------------------------------------------------------------------------
void RadiusDecalUpdate::xfer(Xfer* xfer) {

    // version
    XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);

    // extend base class
    UpdateModule::xfer(xfer);

    // decal, if any
    m_deliveryDecal.xferRadiusDecal(xfer);

    xfer->xferBool(&m_killWhenNoLongerAttacking);
}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void RadiusDecalUpdate::loadPostProcess() {

    // extend base class
    UpdateModule::loadPostProcess();
}
