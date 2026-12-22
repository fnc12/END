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

// FILE: DieModule.cpp ////////////////////////////////////////////////////////////////////////////
// Author:
// Desc:
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#define DEFINE_OBJECT_STATUS_NAMES
#define DEFINE_SURFACECATEGORY_NAMES
#include "Common/Xfer.h"
#include "GameClient/Drawable.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/LocomotorSet.h"
#include "GameLogic/Module/DieModule.h"
#include "GameLogic/Module/DieModuleDeathRule.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"

#include <array>

//-------------------------------------------------------------------------------------------------
DieMuxData::DieMuxData() :
    m_deathTypes(DEATH_TYPE_FLAGS_ALL), m_veterancyLevels(VETERANCY_LEVEL_FLAGS_ALL), m_surfaces(ALL_SURFACES) {}

//-------------------------------------------------------------------------------------------------
// END @refactor fnc12 15/12/2026 The field table is a std::array (no C arrays), the same entries.
const FieldParse* DieMuxData::getFieldParse() {
    static const std::array<FieldParse, 6> dataFieldParse = {{
        {"DeathTypes", INI::parseDeathTypeFlags, nullptr, offsetof(DieMuxData, m_deathTypes)},
        {"VeterancyLevels", INI::parseVeterancyLevelFlags, nullptr, offsetof(DieMuxData, m_veterancyLevels)},
        {"ExemptStatus", ObjectStatusMaskType::parseFromINI, nullptr, offsetof(DieMuxData, m_exemptStatus)},
        {"RequiredStatus", ObjectStatusMaskType::parseFromINI, nullptr, offsetof(DieMuxData, m_requiredStatus)},
        // END @feature fnc12 15/12/2026 Surfaces (DieModule.h).
        {"Surfaces", INI::parseBitString32, TheLocomotorSurfaceTypeNames, offsetof(DieMuxData, m_surfaces)},
        {nullptr, nullptr, nullptr, 0},
    }};
    return dataFieldParse.data();
}

//-------------------------------------------------------------------------------------------------
void DieModuleData::buildFieldParse(MultiIniFieldParse& p) {
    BehaviorModuleData::buildFieldParse(p);
    p.add(DieMuxData::getFieldParse(), offsetof(DieModuleData, m_dieMuxData));
}

//-------------------------------------------------------------------------------------------------
Bool DieMuxData::isDieApplicable(const Object& object, const DamageInfo& damageInfo) const {
    // wrong death type? punt
    if (!getDeathTypeFlag(m_deathTypes, damageInfo.in.m_deathType)) {
        return false;
    }
    return matchesObject(object);
}

//-------------------------------------------------------------------------------------------------
Bool DieMuxData::isBookkeepingApplicable(const Object& object, const DamageInfo& damageInfo) const {
    if (!DieModuleDeathRule().bookkeepingMatchesDeathType(damageInfo.in.m_deathType, m_deathTypes)) {
        return false;
    }
    return matchesObject(object);
}

//-------------------------------------------------------------------------------------------------
Bool DieMuxData::appliesToDeathOfRemains(const Object& object, const DamageInfo& damageInfo) const {
    return DieModuleDeathRule().callsRemains(damageInfo.in.m_deathType, isDieApplicable(object, damageInfo));
}

//-------------------------------------------------------------------------------------------------
Bool DieMuxData::matchesObject(const Object& object) const {
    // wrong vet level? punt
    if (!getVeterancyLevelFlag(m_veterancyLevels, object.getVeterancyLevel())) {
        return false;
    }

    // all 'exempt' bits must be clear for us to run.
    if (!object.getStatusBits().testForNone(m_exemptStatus)) {
        return false;
    }

    // all 'required' bits must be set for us to run.
    if (!object.getStatusBits().testForAll(m_requiredStatus)) {
        return false;
    }

    // The surface the object dies on must be one of the module's Surfaces.
    if (m_surfaces != ALL_SURFACES) {
        const Coord3D& position = *object.getPosition();
        const LocomotorSurfaceTypeMask surface =
            TheTerrainLogic->isUnderwater(position.x, position.y) ? LOCOMOTORSURFACE_WATER : LOCOMOTORSURFACE_GROUND;
        if ((m_surfaces & surface) == 0) {
            return false;
        }
    }

    return true;
}

//-------------------------------------------------------------------------------------------------
Bool DieModuleData::isDieApplicable(const Object& object, const DamageInfo& damageInfo) const {
    return m_dieMuxData.isDieApplicable(object, damageInfo);
}

//-------------------------------------------------------------------------------------------------
Bool DieModuleInterface::appliesToDeath(const DamageInfo& damageInfo) const {
    return DieModuleDeathRule().callsRemainsWithoutDeathTypes(damageInfo.in.m_deathType);
}

//-------------------------------------------------------------------------------------------------
DieModuleInterface* DieModule::getDie() {
    return this;
}

//-------------------------------------------------------------------------------------------------
Bool DieModule::appliesToDeath(const DamageInfo& damageInfo) const {
    return getDieModuleData()->m_dieMuxData.appliesToDeathOfRemains(*getObject(), damageInfo);
}

//-------------------------------------------------------------------------------------------------
Bool DieModule::isDieApplicable(const DamageInfo* damageInfo) const {
    return getDieModuleData()->isDieApplicable(*getObject(), *damageInfo);
}

//-------------------------------------------------------------------------------------------------
Bool DieModule::isBookkeepingApplicable(const DamageInfo* damageInfo) const {
    return getDieModuleData()->m_dieMuxData.isBookkeepingApplicable(*getObject(), *damageInfo);
}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void DieModule::crc(Xfer* xfer) {

    // extend base class
    BehaviorModule::crc(xfer);
}

// ------------------------------------------------------------------------------------------------
/** Xfer Method */
// ------------------------------------------------------------------------------------------------
void DieModule::xfer(Xfer* xfer) {

    // version
    XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);

    // call base class
    BehaviorModule::xfer(xfer);
}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void DieModule::loadPostProcess() {

    // call base class
    BehaviorModule::loadPostProcess();
}
