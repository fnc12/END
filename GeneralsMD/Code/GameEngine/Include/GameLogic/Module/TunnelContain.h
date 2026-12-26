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

// FILE: TunnelContain.h ////////////////////////////////////////////////////////////////////////////
// Author: Graham Smallwood, March 2002
// Desc:   A version of OpenContain that overrides where the passengers are stored: the Owning Player's
//					TunnelTracker.  All queries about capacity and contents are also redirected.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "GameLogic/Module/OpenContain.h"
#include "GameLogic/Module/HealContain.h"
#include "GameLogic/Module/DieModule.h"
#include "GameLogic/Module/CreateModule.h"
#include "Common/GameMemory.h"
class Team;

//-------------------------------------------------------------------------------------------------
class TunnelContainModuleData : public OpenContainModuleData {
  public:
    Real m_framesForFullHeal;  ///< time (in frames) something becomes fully healed

    TunnelContainModuleData() {

        // by default, takes no time to heal ppl
        m_framesForFullHeal = 1.0f;

        //
        // by default we say that transports can have infantry inside them, this will be totally
        // overwritten by any data provided from the INI entry tho
        //
        m_allowInsideKindOf = MAKE_KINDOF_MASK(KINDOF_INFANTRY);
    }

    static void buildFieldParse(MultiIniFieldParse& p) {
        OpenContainModuleData::buildFieldParse(p);

        static const FieldParse dataFieldParse[] = {{"TimeForFullHeal",
                                                     INI::parseDurationReal,
                                                     nullptr,
                                                     offsetof(TunnelContainModuleData, m_framesForFullHeal)},
                                                    {nullptr, nullptr, nullptr, 0}};
        p.add(dataFieldParse);
    }
};

class TunnelContain : public OpenContain, public CreateModuleInterface {

    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(TunnelContain, "TunnelContain")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(TunnelContain, TunnelContainModuleData)

  public:
    TunnelContain(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool declaration

    CreateModuleInterface* getCreate() override {
        return this;
    }
    static Int getInterfaceMask() {
        return OpenContain::getInterfaceMask() | (MODULEINTERFACE_CREATE);
    }

    OpenContain* asOpenContain() override {
        return this;
    }  ///< treat as open container
    Bool isGarrisonable() const override {
        return false;
    }  ///< can this unit be Garrisoned? (ick)
    Bool isBustable() const override {
        return TRUE;
    }  ///< can this container get busted by a bunkerbuster
    Bool isHealContain() const override {
        return false;
    }  ///< true when container only contains units while healing (not a transport!)
    Bool isTunnelContain() const override {
        return TRUE;
    }
    Bool isImmuneToClearBuildingAttacks() const override {
        return true;
    }
    Bool isSpecialOverlordStyleContainer() const override {
        return FALSE;
    }

    void onContaining(Object* obj, Bool wasSelected) override;  ///< object now contains 'obj'
    void onRemoving(Object* obj) override;  ///< object no longer contains 'obj'
    void onSelling()
        override;  ///< Container is being sold.  Tunnel responds by kicking people out if this is the last tunnel.
#if !(RTS_GENERALS && RETAIL_COMPATIBLE_CRC)
    void onCapture(Player* oldOwner, Player* newOwner) override;  // Need to change who we are registered with.
#endif

    void orderAllPassengersToExit(CommandSourceType commandSource, Bool instantly)
        override;  ///< All of the smarts of exiting are in the passenger's AIExit. removeAllFrommContain is a last ditch system call, this is the game Evacuate
    void orderAllPassengersToIdle(CommandSourceType commandSource) override;  ///< Just like it sounds

    Bool isValidContainerFor(const Object* obj, Bool checkCapacity) const override;
    void addToContainList(Object* obj)
        override;  ///< The part of AddToContain that inheritors can override (Can't do whole thing because of all the private stuff involved)
    void removeFromContain(Object* obj,
                           Bool exposeStealthUnits = FALSE) override;  ///< remove 'obj' from contain list
    void removeAllContained(Bool exposeStealthUnits = FALSE) override;  ///< remove all objects on contain list
    void harmAndForceExitAllContained(DamageInfo* info) override;
    void killAllContained() override;  ///< kill all objects on contain list

    // contain list access
    void iterateContained(ContainIterateFunc func, void* userData, Bool reverse) override;
    UnsignedInt getContainCount() const override;
    UnsignedInt getHeroUnitsContained() const override;
    Int getContainMax() const override;
    Int getSlotsWantedByObjectsWantingToEnter() const override;
    const ContainedItemsList* getContainedItemsList() const override;
    Bool isContained(const Object* obj) const override;
    virtual UnsignedInt
    getFullTimeForHeal() const;  ///< Returns the time in frames until a contained object becomes fully healed
    Bool isDisplayedOnControlBar() const override {
        return TRUE;
    }  ///< Does this container display its contents on the ControlBar?
    Bool isKickOutOnCapture() override {
        return FALSE;
    }  ///< Caves and Tunnels don't kick out on capture.

    // override the onDie we inherit from OpenContain
    void onDie(const DamageInfo* damageInfo) override;  ///< the die callback

    void onDelete() override;
    void onCreate() override;
    void onObjectCreated() override;
    void onBuildComplete() override;
    Bool shouldDoOnBuildComplete() const override {
        return m_needToRunOnBuildComplete;
    }

    // so that the ppl within the tunnel network can get healed
    UpdateSleepTime update() override;  ///< called once per frame

  protected:
    void scatterToNearbyPosition(Object* obj);
    Bool m_needToRunOnBuildComplete;
    Bool
        m_isCurrentlyRegistered;  ///< Keeps track if this is registered with the player, so we don't double remove and mess up
};
