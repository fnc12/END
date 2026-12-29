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

// FILE: RadiusDecalUpdate.h /////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "GameLogic/Module/UpdateModule.h"
#include "GameClient/RadiusDecal.h"

//-------------------------------------------------------------------------------------------------
class RadiusDecalUpdateModuleData : public UpdateModuleData {
  public:
    // A decal the object shows around itself all the time, from its first update to its end (a map's INI: the
    // hospital's healing radius on the map Corridors), as EA shows a delivery's target (DeliverPayloadAIUpdate) with
    // the same module: "Decal" (a radius decal template, as a radius cursor's: Texture, Style, OpacityMin, OpacityMax,
    // OpacityThrobTime, Color, OnlyVisibleToOwningPlayer) and "DecalRadius" (world units; 0, the default, shows none,
    // so EA's objects of this module keep their behaviour). The decal is the client's: the logic does not read it.
    RadiusDecalTemplate shownDecalTemplate;
    Real shownDecalRadius = 0.0f;

    RadiusDecalUpdateModuleData() {}

    static void buildFieldParse(MultiIniFieldParse& p) {
        UpdateModuleData::buildFieldParse(p);
        static const FieldParse dataFieldParse[] = {
            {"Decal",
             RadiusDecalTemplate::parseRadiusDecalTemplate,
             nullptr,
             offsetof(RadiusDecalUpdateModuleData, shownDecalTemplate)},
            {"DecalRadius", INI::parseReal, nullptr, offsetof(RadiusDecalUpdateModuleData, shownDecalRadius)},
            {nullptr, nullptr, nullptr, 0}};
        p.add(dataFieldParse);
    }
};

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
class RadiusDecalUpdate : public UpdateModule {

    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(RadiusDecalUpdate, "RadiusDecalUpdate")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(RadiusDecalUpdate, RadiusDecalUpdateModuleData)

  public:
    RadiusDecalUpdate(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool declaration

    //void createRadiusDecal( const Coord3D& pos );
    void createRadiusDecal(const RadiusDecalTemplate& radiusDecalTemplate, Real radius, const Coord3D& pos);
    void killWhenNoLongerAttacking(Bool v) {
        m_killWhenNoLongerAttacking = v;
    }
    void killRadiusDecal();

    UpdateSleepTime update() override;

    // The radius of the decal the module data asks the object to show all the time (shownDecalRadius) while it shows
    // it, 0 otherwise (none asked, or not yet made: the first update makes it, a load makes it again).
    Real getShownDecalRadius() const;

  private:
    // Whether the module data asks for a decal around the object all the time.
    bool showsDecalAllTheTime() const;

    RadiusDecal m_deliveryDecal;
    Bool m_killWhenNoLongerAttacking;
};
