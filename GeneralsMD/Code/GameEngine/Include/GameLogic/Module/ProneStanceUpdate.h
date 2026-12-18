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

// END @feature fnc12 17/12/2026 A stance an infantry unit toggles with a special power button: lying down (the
// PRONE model condition), it moves at a share of its speed and takes a share of all damage, and it stands up when
// it enters a building or a transport. A map's INI gives it to the units it wants (the crawl of Pripyat V3):
//
//   Behavior = SpecialAbility ModuleTag_EndCrawlPower
//     SpecialPowerTemplate = SpecialAbilityEndCrawl
//     UpdateModuleStartsAttack = No
//   End
//   Behavior = ProneStanceUpdate ModuleTag_EndCrawl
//     SpecialPowerTemplate = SpecialAbilityEndCrawl
//     RequiredUpgrade = Upgrade_EndCrawlTraining   ; a player upgrade (none: always)
//     SpeedShare = 0.5
//     DamageShare = 0.5
//   End

#pragma once

#include "GameLogic/Module/UpdateModule.h"

class CommandButton;
class SpecialPowerTemplate;
class UpgradeTemplate;
class Waypoint;
enum CommandOption CPP_11( : Int);

#include "GameLogic/Module/SpecialPowerUpdateModule.h"

//-------------------------------------------------------------------------------------------------
class ProneStanceUpdateModuleData : public ModuleData {
  public:
    ProneStanceUpdateModuleData();
    static void buildFieldParse(MultiIniFieldParse& multiIniFieldParse);

    const SpecialPowerTemplate* specialPowerTemplate;
    const UpgradeTemplate* requiredUpgrade;
    Real speedShare;
    Real damageShare;
};

//-------------------------------------------------------------------------------------------------
class ProneStanceUpdate : public SpecialPowerUpdateModule {
    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(ProneStanceUpdate, "ProneStanceUpdate")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(ProneStanceUpdate, ProneStanceUpdateModuleData);

  public:
    ProneStanceUpdate(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool declaration

    // Whether the unit lies down now.
    Bool isProne() const;
    // Whether the unit may lie down now: its player has the required upgrade and it is not inside a container.
    Bool canGoProne() const;
    const SpecialPowerTemplate* getSpecialPowerTemplate() const;

    // SpecialPowerUpdateInterface
    virtual Bool initiateIntentToDoSpecialPower(const SpecialPowerTemplate* specialPowerTemplate,
                                                const Object* targetObject,
                                                const Coord3D* targetPosition,
                                                const Waypoint* waypoint,
                                                UnsignedInt commandOptions) override;
    virtual Bool isSpecialAbility() const override;
    virtual Bool isSpecialPower() const override;
    virtual Bool isActive() const override;
    virtual SpecialPowerUpdateInterface* getSpecialPowerUpdateInterface() override;
    virtual CommandOption getCommandOption() const override;
    virtual Bool isPowerCurrentlyInUse(const CommandButton* commandButton = nullptr) const override;
    virtual Bool doesSpecialPowerHaveOverridableDestinationActive() const override;
    virtual Bool doesSpecialPowerHaveOverridableDestination() const override;
    virtual void setSpecialPowerOverridableDestination(const Coord3D* location) override;

    virtual UpdateSleepTime update() override;
    // A unit lying down may still be disabled (EMP, a hacker): it keeps lying, so the update runs.
    virtual DisabledMaskType getDisabledTypesToProcess() const override;

  private:
    void goProne();
    void standUp();
    // The unit's current locomotor moves at speedShare of its speed while it lies (its set may change meanwhile).
    void capLocomotorSpeed(Bool capped);

    Bool prone;
};
