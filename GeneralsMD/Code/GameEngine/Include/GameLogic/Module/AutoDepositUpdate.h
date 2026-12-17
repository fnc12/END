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

// FILE: AutoDepositUpdate.h /////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Electronic Arts Pacific.
//
//                       Confidential Information
//                Copyright (C) 2002 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
//	created:	Aug 2002
//
//	Filename: 	AutoDepositUpdate.h
//
//	author:		Chris Huybregts
//
//	purpose:	Auto Deposit Update Module
//
//-----------------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////////////

#pragma once

//-----------------------------------------------------------------------------
// SYSTEM INCLUDES ////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// USER INCLUDES //////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
#include "GameLogic/Module/UpdateModule.h"

#include <vector>
//-----------------------------------------------------------------------------
// FORWARD REFERENCES /////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
class Object;
class Player;
class Thing;
class ThingTemplate;
void parseUpgradePair(INI* ini, void* instance, void* store, const void* userData);
struct upgradePair {
    std::string type;
    Int amount;
};

//-----------------------------------------------------------------------------
// TYPE DEFINES ///////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
class AutoDepositUpdateModuleData : public UpdateModuleData {
  public:
    UnsignedInt m_depositFrame;
    Int m_depositAmount;
    Int m_initialCaptureBonus;
    Bool m_isActualMoney;
    std::list<upgradePair> m_upgradeBoost;

    AutoDepositUpdateModuleData() {
        m_depositFrame = 0;
        m_depositAmount = 0;
        m_initialCaptureBonus = 0;
        m_isActualMoney = TRUE;
        m_upgradeBoost.clear();
    }

    static void buildFieldParse(MultiIniFieldParse& p) {
        UpdateModuleData::buildFieldParse(p);
        static const FieldParse dataFieldParse[] = {
            {"DepositTiming",
             INI::parseDurationUnsignedInt,
             nullptr,
             offsetof(AutoDepositUpdateModuleData, m_depositFrame)},
            {"DepositAmount", INI::parseInt, nullptr, offsetof(AutoDepositUpdateModuleData, m_depositAmount)},
            {"InitialCaptureBonus",
             INI::parseInt,
             nullptr,
             offsetof(AutoDepositUpdateModuleData, m_initialCaptureBonus)},
            {"ActualMoney", INI::parseBool, nullptr, offsetof(AutoDepositUpdateModuleData, m_isActualMoney)},
            {"UpgradedBoost", parseUpgradePair, nullptr, offsetof(AutoDepositUpdateModuleData, m_upgradeBoost)},
            {nullptr, nullptr, nullptr, 0}};
        p.add(dataFieldParse);
    }
};

//-------------------------------------------------------------------------------------------------
class AutoDepositUpdate : public UpdateModule {

    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(AutoDepositUpdate, "AutoDepositUpdate")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(AutoDepositUpdate, AutoDepositUpdateModuleData)

  public:
    AutoDepositUpdate(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool declaration

    void awardInitialCaptureBonus(Player* player);  // Test and award the initial capture bonus
    // GeneralsX @refactor fnc12 02/12/2026 override without virtual.
    UpdateSleepTime update() override;

    // GeneralsX @feature fnc12 02/12/2026 What one payout deposits, before upgrade boosts: the live
    // deposit table's amount of this object's type (LiveDepositTable.h), which the legacy
    // OIL_DERRICK_SET_INCOME actions and the END triggers' DepositAmount write.
    Int getIncome() const;

    static AutoDepositUpdate* findOn(Object* obj);  ///< the object's AutoDepositUpdate, or null

  protected:
    Int getUpgradedSupplyBoost() const;

    UnsignedInt m_depositOnFrame;
    Bool m_awardInitialCaptureBonus;
    Bool m_initialized;
};

//-----------------------------------------------------------------------------
// INLINING ///////////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// EXTERNALS //////////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------

// GeneralsX @feature fnc12 28/11/2026 Which objects and object types the oil derrick income script
// actions and the income display act on: those with an AutoDepositUpdate, of an object type (a
// template, its reskins and build variations, or an object type list; empty: any type).
// GeneralsX @feature fnc12 02/12/2026 No owner any more: the income is one value per type for every
// player (the live deposit table, END-TRIGGERS-DESIGN.md 8.2).
class AutoDepositIncomeFilter {
  public:
    explicit AutoDepositIncomeFilter(const AsciiString& objectType);

    /// The object's AutoDepositUpdate when the object passes the filter, else null.
    AutoDepositUpdate* match(Object* obj) const;

    /// Whether objects of the type pass the filter.
    Bool matchesType(const ThingTemplate& thingTemplate) const;

  private:
    std::vector<const ThingTemplate*> m_templates;
    Bool m_anyType;
};
