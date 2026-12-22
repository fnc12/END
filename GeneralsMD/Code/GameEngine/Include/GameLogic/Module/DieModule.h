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

// FILE: DieModule.h /////////////////////////////////////////////////////////////////////////////////
// Author: Colin Day, September 2001
// Desc:
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/Module.h"
#include "GameLogic/Damage.h"
#include "GameLogic/Module/BehaviorModule.h"
#include "Common/ObjectStatusTypes.h"
#include "GameLogic/LocomotorSurfaceTypeMask.h"

//-------------------------------------------------------------------------------------------------
/** OBJECT DIE MODULE base class */
//-------------------------------------------------------------------------------------------------

//-------------------------------------------------------------------------------------------------
class DieModuleInterface {
  public:
    virtual void onDie(const DamageInfo* damageInfo) = 0;

    // Whether Object::onDie calls onDie for this death (DieModuleDeathRule). This default is a remains module whose
    // class has no death types of its own: as ALL, so every death but SWALLOWED. Classes with DieMuxData answer from
    // it, bookkeeping classes answer yes.
    virtual Bool appliesToDeath(const DamageInfo& damageInfo) const;
};

//-------------------------------------------------------------------------------------------------
class DieMuxData  // does NOT inherit from ModuleData.
{
  public:
    DeathTypeFlags m_deathTypes;
    VeterancyLevelFlags m_veterancyLevels;
    ObjectStatusMaskType m_exemptStatus;  ///< die module is ignored if any of these status bits are set
    ObjectStatusMaskType m_requiredStatus;  ///< die module is ignored if any of these status bits are clear
    // END @feature fnc12 15/12/2026 Surfaces: where the object must die for the module to run, in the
    // locomotors' names (Locomotor's Surfaces): WATER when the ground under it is under water
    // (TerrainLogic::isUnderwater), GROUND elsewhere. All surfaces by default (EA's data never names it), so a ship's
    // death can sink it on the water and leave a wreck on a beach.
    LocomotorSurfaceTypeMask m_surfaces;

    DieMuxData();
    static const FieldParse* getFieldParse();

    Bool isDieApplicable(const Object& object, const DamageInfo& damageInfo) const;

    // The test of a bookkeeping module (DieModuleDeathRule): as isDieApplicable, but a SWALLOWED death matches the
    // death types whatever they are.
    Bool isBookkeepingApplicable(const Object& object, const DamageInfo& damageInfo) const;

    // A remains module's answer to DieModuleInterface::appliesToDeath (DieModuleDeathRule::callsRemains).
    Bool appliesToDeathOfRemains(const Object& object, const DamageInfo& damageInfo) const;

  private:
    // Everything isDieApplicable tests but the death type: the veterancy level, the statuses, the surface.
    Bool matchesObject(const Object& object) const;
};

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

//-------------------------------------------------------------------------------------------------
class DieModuleData : public BehaviorModuleData {
  public:
    DieMuxData m_dieMuxData;

    // END @refactor fnc12 15/12/2026 Defined in DieModule.cpp, not in the header (member bodies in the .cpp).
    static void buildFieldParse(MultiIniFieldParse& p);

    Bool isDieApplicable(const Object& object, const DamageInfo& damageInfo) const;
};

//-------------------------------------------------------------------------------------------------
class DieModule : public BehaviorModule, public DieModuleInterface {

    MEMORY_POOL_GLUE_ABC(DieModule)
    MAKE_STANDARD_MODULE_MACRO_ABC(DieModule)
    MAKE_STANDARD_MODULE_DATA_MACRO_ABC(DieModule, DieModuleData)

  public:
    DieModule(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype defined by MemoryPoolObject

    static Int getInterfaceMask() {
        return MODULEINTERFACE_DIE;
    }

    // BehaviorModule
    DieModuleInterface* getDie() override;

    // A remains module (DieModuleDeathRule): its DieMuxData decides a SWALLOWED death. The bookkeeping die modules
    // (UpgradeDie, SpecialPowerCompletionDie, DamDie) answer yes.
    Bool appliesToDeath(const DamageInfo& damageInfo) const override;

  protected:
    Bool isDieApplicable(const DamageInfo* damageInfo) const;

    // The test of a bookkeeping die module in its onDie (DieMuxData::isBookkeepingApplicable).
    Bool isBookkeepingApplicable(const DamageInfo* damageInfo) const;
};
inline DieModule::DieModule(Thing* thing, const ModuleData* moduleData) : BehaviorModule(thing, moduleData) {}
inline DieModule::~DieModule() {}
