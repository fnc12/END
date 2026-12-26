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

// FILE: OpenContain.h ////////////////////////////////////////////////////////////////////////////
// Author: Colin Day, November 2001
// Desc:   The OpenContainer ContainModule allows objects to be contained inside of other
//				 objects.  There is a set of functionality that will be common to
//				 all container modules that provides the actual containment
//				 implementations, those implementations are found here
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "GameLogic/Module/BehaviorModule.h"
#include "GameLogic/Module/CollideModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/Module/DieModule.h"
#include "GameLogic/Module/DamageModule.h"
#include "Common/AudioEventRTS.h"
#include "Common/KindOf.h"
#include "Common/GameMemory.h"
#include "Common/ModelState.h"

// ------------------------------------------------------------------------------------------------
enum { CONTAIN_MAX_UNKNOWN = -1 };  // means we don't care, infinite, unassigned, whatever

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
class OpenContainModuleData : public UpdateModuleData {

  public:
    DieMuxData m_dieMuxData;
    Int m_containMax;  ///< how many things we can have inside (-1 = "I don't care")
    AudioEventRTS m_enterSound;  ///< sound to play on entering
    AudioEventRTS m_exitSound;  ///< sound to play on exiting
    Bool m_passengersAllowedToFire;  ///< Can the passengers shoot out of us?
    Bool m_passengersInTurret;  ///< The Firepoint bones are in our turret, not our chassis
    Int m_numberOfExitPaths;  ///< Will alternate through ExitStart/End paths as we exit people.
    Real m_damagePercentageToUnits;
    Bool m_isBurnedDeathToUnits;  ///< Turn off the hardcoded burn death when killing guys in transport
    UnsignedInt m_doorOpenTime;
    KindOfMaskType
        m_allowInsideKindOf;  ///< objects must have at least one of these kind of bits set to be contained by us
    KindOfMaskType m_forbidInsideKindOf;  ///< objects must have NONE of these kind of bits set to be contained by us
    Bool m_weaponBonusPassedToPassengers;  ///< Do our passengers get to use our weapon bonuses?
    Bool m_allowAlliesInside;  ///< allow allies inside us
    Bool m_allowEnemiesInside;  ///< allow enemies inside us
    Bool m_allowNeutralInside;  ///< allow neutral inside us

    OpenContainModuleData();
    static void buildFieldParse(MultiIniFieldParse& p);
};

//-------------------------------------------------------------------------------------------------
/** An open container can actually contain other objects */
//-------------------------------------------------------------------------------------------------
class OpenContain : public UpdateModule,
                    public ContainModuleInterface,
                    public CollideModuleInterface,
                    public DieModuleInterface,
                    public DamageModuleInterface,
                    public ExitInterface {

    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(OpenContain, "OpenContain")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(OpenContain, OpenContainModuleData)

  public:
    OpenContain(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool declaration

    ContainModuleInterface* getContain() override {
        return this;
    }
    CollideModuleInterface* getCollide() override {
        return this;
    }
    DieModuleInterface* getDie() override {
        return this;
    }
    DamageModuleInterface* getDamage() override {
        return this;
    }
    static Int getInterfaceMask() {
        return UpdateModule::getInterfaceMask() | (MODULEINTERFACE_CONTAIN) | (MODULEINTERFACE_COLLIDE) |
               (MODULEINTERFACE_DIE) | (MODULEINTERFACE_DAMAGE);
    }

    void onDie(const DamageInfo* damageInfo) override;  ///< the die callback
    // A bookkeeping module (DieModuleDeathRule): every death reaches it, SWALLOWED included.
    Bool appliesToDeath(const DamageInfo& damageInfo) const override;
    void onDelete() override;  ///< Last possible moment cleanup
    void onCapture(Player* oldOwner, Player* newOwner) override {}

    // CollideModuleInterface
    void onCollide(Object* other, const Coord3D* loc, const Coord3D* normal) override;
    Bool wouldLikeToCollideWith(const Object* other) const override {
        return false;
    }
    Bool isCarBombCrateCollide() const override {
        return false;
    }
    Bool isHijackedVehicleCrateCollide() const override {
        return false;
    }
    Bool isRailroad() const override {
        return false;
    }
    Bool isSalvageCrateCollide() const override {
        return false;
    }
    Bool isSabotageBuildingCrateCollide() const override {
        return FALSE;
    }

    // UpdateModule
    UpdateSleepTime update() override;  ///< called once per frame

    // ContainModuleInterface
    OpenContain* asOpenContain() override {
        return this;
    }  ///< treat as open container

    // DamageModuleInterface
    void onDamage(DamageInfo* damageInfo) override {};  ///< damage callback
    void onHealing(DamageInfo* damageInfo) override {};  ///< healing callback
    void onBodyDamageStateChange(const DamageInfo* damageInfo,
                                 BodyDamageType oldState,
                                 BodyDamageType newState) override {};  ///< state change callback

    // our object changed position... react as appropriate.
    void containReactToTransformChange() override;

    Bool calcBestGarrisonPosition(Coord3D* sourcePos, const Coord3D* targetPos) override {
        return FALSE;
    }
    Bool attemptBestFirePointPosition(Object* source, Weapon* weapon, Object* victim) override {
        return FALSE;
    }
    Bool attemptBestFirePointPosition(Object* source, Weapon* weapon, const Coord3D* targetPos) override {
        return FALSE;
    }

    ///< if my object gets selected, then my visible passengers should, too
    ///< this gets called from
    void clientVisibleContainedFlashAsSelected() override {};

    const Player* getApparentControllingPlayer(const Player* observingPlayer) const override {
        return nullptr;
    }
    void recalcApparentControllingPlayer() override {}

    void onContaining(Object* obj, Bool wasSelected) override;  ///< object now contains 'obj'
    void onRemoving(Object* obj) override;  ///< object no longer contains 'obj'
    void onSelling() override;  ///< Container is being sold.  Open responds by kicking people out

    void orderAllPassengersToExit(CommandSourceType commandSource, Bool instantly)
        override;  ///< All of the smarts of exiting are in the passenger's AIExit. removeAllFrommContain is a last ditch system call, this is the game Evacuate
    void orderAllPassengersToIdle(CommandSourceType commandSource) override;  ///< Just like it sounds
    void orderAllPassengersToHackInternet(CommandSourceType) override;  ///< Just like it sounds
    void markAllPassengersDetected()
        override;  ///< Cool game stuff got added to the system calls since this layer didn't exist, so this regains that functionality

    // default OpenContain has unlimited capacity...!
    Bool isValidContainerFor(const Object* obj, Bool checkCapacity) const override;
    void addToContain(Object* obj) override;  ///< add 'obj' to contain list
    void addToContainList(Object* obj)
        override;  ///< The part of AddToContain that inheritors can override (Can't do whole thing because of all the private stuff involved)
    void removeFromContain(Object* obj, Bool exposeStealthUnits = FALSE) override;  ///< remove 'obj' from contain list
    void removeAllContained(Bool exposeStealthUnits = FALSE) override;  ///< remove all objects on contain list
    void killAllContained() override;  ///< kill all objects on contain list
    void harmAndForceExitAllContained(DamageInfo* info) override;  // apply canned damage against those contains
    Bool isEnclosingContainerFor(
        const Object* obj) const override;  ///< Does this type of Contain Visibly enclose its contents?
    Bool
    isPassengerAllowedToFire(ObjectID id = INVALID_ID) const override;  ///< Hey, can I shoot out of this container?

    void setPassengerAllowedToFire(Bool permission = TRUE) override {
        m_passengerAllowedToFire = permission;
    }  ///< Hey, can I shoot out of this container?

    void setOverrideDestination(const Coord3D*) override {
    }  ///< Instead of falling peacefully towards a clear spot, I will now aim here
    Bool isDisplayedOnControlBar() const override {
        return FALSE;
    }  ///< Does this container display its contents on the ControlBar?
    Int getExtraSlotsInUse() override {
        return 0;
    }
    Bool isKickOutOnCapture() override {
        return TRUE;
    }  ///< By default, yes, all contain modules kick passengers out on capture

    // contain list access
    void iterateContained(ContainIterateFunc func, void* userData, Bool reverse) override;
    UnsignedInt getContainCount() const override {
        return m_containListSize;
    }
    const ContainedItemsList* getContainedItemsList() const override {
        return &m_containList;
    }
    Bool isContained(const Object* obj) const override;
    const Object* friend_getRider() const override {
        return nullptr;
    }  ///< Damn.  The draw order dependency bug for riders means that our draw module needs to cheat to get around it.
    Real getContainedItemsMass() const override;
    UnsignedInt getStealthUnitsContained() const override {
        return m_stealthUnitsContained;
    }
    UnsignedInt getHeroUnitsContained() const override {
        return m_heroUnitsContained;
    }

    PlayerMaskType getPlayerWhoEntered() const override {
        return m_playerEnteredMask;
    }

    Int getContainMax() const override;

    // ExitInterface
    Bool isExitBusy() const override {
        return FALSE;
    }  ///< Contain style exiters are getting the ability to space out exits, so ask this before reserveDoor as a kind of no-commitment check.
    ExitDoorType reserveDoorForExit(const ThingTemplate* objType, Object* specificObject) override {
        return DOOR_1;
    }
    void exitObjectViaDoor(Object* newObj, ExitDoorType exitDoor) override;
    void exitObjectInAHurry(Object* newObj) override;

    void unreserveDoorForExit(ExitDoorType exitDoor) override { /*nothing*/ }
    void exitObjectByBudding(Object* newObj, Object* budHost) override {
        return;
    };

    void setRallyPoint(const Coord3D* pos) override;  ///< define a "rally point" for units to move towards
    const Coord3D* getRallyPoint() const override;  ///< define a "rally point" for units to move towards
    Bool getExitPosition(Coord3D& exitPosition) const override {
        return FALSE;
    };  ///< access to the "Door" position of the production object
    Bool getNaturalRallyPoint(Coord3D& rallyPoint, Bool offset = TRUE)
        const override;  ///< get the natural "rally point" for units to move towards

    ExitInterface* getContainExitInterface() override {
        return this;
    }

    Bool isGarrisonable() const override {
        return false;
    }  ///< can this unit be Garrisoned? (ick)
    Bool isBustable() const override {
        return false;
    }  ///< can this container get busted by a bunkerbuster
    Bool isHealContain() const override {
        return false;
    }  ///< true when container only contains units while healing (not a transport!)
    Bool isTunnelContain() const override {
        return FALSE;
    }
    Bool isRiderChangeContain() const override {
        return FALSE;
    }
    Bool isSpecialZeroSlotContainer() const override {
        return false;
    }
    Bool isImmuneToClearBuildingAttacks() const override {
        return true;
    }
    Bool isSpecialOverlordStyleContainer() const override {
        return false;
    }
    Bool isAnyRiderAttacking() const override;

    /**
		this is used for containers that must do something to allow people to enter or exit...
		eg, land (for Chinook), open door (whatever)... it's called with wants=WANTS_TO_ENTER
		when something is in the enter state, and wants=ENTS_NOTHING when the unit has
		either entered, or given up...
	*/
    void onObjectWantsToEnterOrExit(Object* obj, ObjectEnterExitType wants) override;

    // returns true iff there are objects currently waiting to enter.
    Bool hasObjectsWantingToEnterOrExit() const override;

    Int getSlotsWantedByObjectsWantingToEnter() const override;
    Int getSlotsTakenBy(const Object& object) const override;
    // The room only this container's own objects on their way in will take (a tunnel's, for its network's sum).
    Int getSlotsWantedByObjectsWantingToEnterThisContainer() const;

    void processDamageToContained(Real percentDamage) override;  ///< Do our % damage to units now.
#if RETAIL_COMPATIBLE_CRC
    void processDamageToContainedInternal(Object* const* objects, size_t size, Real percentDamage);
#endif

    Bool isWeaponBonusPassedToPassengers() const override;
    WeaponBonusConditionFlags getWeaponBonusPassedToPassengers() const override;

    void enableLoadSounds(Bool enable) override {
        m_loadSoundsEnabled = enable;
    }

    Real getDamagePercentageToUnits();
    Object* getClosestRider(const Coord3D* pos) override;

    void setEvacDisposition(EvacDisposition disp) override {};

  protected:
    virtual void
    monitorConditionChanges();  ///< check to see if we need to update our occupant positions from a model change or anything else
    virtual void putObjAtNextFirePoint(Object* obj);  ///< place object at position of the next fire point to use
    virtual void redeployOccupants();  ///< redeploy any objects at firepoints due to a model condition change

    const ContainedItemsList& getContainList() const {
        return m_containList;
    }

    void scatterToNearbyPosition(Object* obj);
    void removeFromContainViaIterator(ContainedItemsList::iterator it,
                                      Bool exposeStealthUnits = FALSE);  ///< remove item from contain list
    void removeFromPassengerViaIterator(ContainedItemsList::iterator it);  ///< remove item from passenger list

    virtual void doLoadSound();
    virtual void doUnloadSound();
    virtual void positionContainedObjectsRelativeToContainer() {}

    virtual void addOrRemoveObjFromWorld(Object* obj, Bool add);

    // exists primarily for TransportContain to override
    virtual void killRidersWhoAreNotFreeToExit() {}

    // A swallowed container's death (ContainerSwallowRule): every rider still alive dies SWALLOWED from the same killer.
    void swallowAllContained(const DamageInfo& containerDeath);
    // One held object (a rider, a carried structure or turret) dies SWALLOWED from the container's killer.
    void swallowObject(Object& swallowedObject, const DamageInfo& containerDeath) const;

    void pruneDeadWanters();

    ContainedItemsList m_containList;  ///< the list of contained objects
    UnsignedInt m_containListSize;  ///< size of contained list
  private:
    typedef std::map<ObjectID, ObjectEnterExitType, std::less<ObjectID> /**/> ObjectEnterExitMap;

    ObjectEnterExitMap m_objectEnterExitInfo;
    UnsignedInt m_stealthUnitsContained;  ///< number of stealth units that can't be seen by enemy players.
    UnsignedInt m_heroUnitsContained;  ///< cached hero count
    Int m_whichExitPath;  ///< Cycles from 1 to n and is used only in modules whose data has numberOfExitPaths > 1.
    UnsignedInt m_doorCloseCountdown;  ///< When should I shut my door.

    std::list<ObjectID> m_xferContainIDList;  ///< for loading m_containList from a save game
    PlayerMaskType m_playerEnteredMask;  ///< Mask of player that entered last, if any.
    UnsignedInt m_lastUnloadSoundFrame;  ///< last frame we did an un-loading sound
    UnsignedInt m_lastLoadSoundFrame;  ///< last frame we did a loading sound

    /// @todo srj -- move this to a lazily-allocated subobject
    enum { MAX_FIRE_POINTS = 32 };
    ModelConditionFlags m_conditionState;  ///< The Drawables current behavior state
    Matrix3D m_firePoints[MAX_FIRE_POINTS];
    Int m_firePointStart;  ///< start firepoint index to use when building becomes occupied
    Int m_firePointNext;  ///< next index to place objects at
    Int m_firePointSize;  ///< how many entries in m_firePoint are valid
    Bool m_noFirePointsInArt;  ///< TRUE when no fire point bones exist in the art

    Coord3D m_rallyPoint;  ///< Where units should move to after they have reached the "natural" rally point
    Bool m_rallyPointExists;  ///< Only move to the rally point if this is true
    Bool m_loadSoundsEnabled;  ///< Don't serialize -- used for disabling sounds during payload creation.
    Bool
        m_passengerAllowedToFire;  ///< Newly promoted from the template data to the module for upgrade overriding access
};
