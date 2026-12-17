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

// FILE: ProductionPrerequisite.cpp /////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:   RTS3
//
// File name: ProductionPrerequisite.cpp
//
// Created:   Steven Johnson, October 2001
//
// Desc:      @todo
//
//-----------------------------------------------------------------------------

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/ProductionPrerequisite.h"
#include "Common/Player.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/Object.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameText.h"
#include "GameClient/AlternativeRequirementNames.h"

#include <array>

//-----------------------------------------------------------------------------
ProductionPrerequisite::ProductionPrerequisite() {
    init();
}

//-----------------------------------------------------------------------------
ProductionPrerequisite::~ProductionPrerequisite() {}

//-----------------------------------------------------------------------------
void ProductionPrerequisite::init() {
    m_prereqUnits.clear();
    m_prereqSciences.clear();
}

//=============================================================================
void ProductionPrerequisite::resolveNames() {
    for (size_t i = 0; i < m_prereqUnits.size(); i++) {

        //
        // note that this will find the template at the "top most" level (not override
        // sub-templates), which is what we want ... we conceptually only have one
        // template for any given thing, it's only the *data* that is overridden
        //
        if (m_prereqUnits[i].name.isNotEmpty()) {
            m_prereqUnits[i].unit = TheThingFactory->findTemplate(m_prereqUnits[i].name);  // might be null

            /** @todo for now removing this assert until we can completely remove
 			the GDF stuff, the problem is that some INI files refer to GDF names, and they
 			aren't yet loaded in the world builder but will all go away later anyway etc */
            DEBUG_ASSERTCRASH(m_prereqUnits[i].unit, ("could not find prereq %s", m_prereqUnits[i].name.str()));

            m_prereqUnits[i].name.clear();  // we're done with it
        }
    }
}

//-----------------------------------------------------------------------------
Int ProductionPrerequisite::calcNumPrereqUnitsOwned(const Player* player, std::array<Int, MAX_PREREQ>& counts) const {
    std::array<const ThingTemplate*, MAX_PREREQ> tmpls;
    Int cnt = m_prereqUnits.size();
    if (cnt > MAX_PREREQ) {
        cnt = MAX_PREREQ;
    }
    for (int i = 0; i < cnt; i++) {
        tmpls[i] = m_prereqUnits[i].unit;
    }
    player->countObjectsByThingTemplate(cnt, tmpls.data(), false, counts.data());
    return cnt;
}

//-----------------------------------------------------------------------------
Int ProductionPrerequisite::getAllPossibleBuildFacilityTemplates(const ThingTemplate* tmpls[], Int maxtmpls) const {
    Int count = 0;
    for (size_t i = 0; i < m_prereqUnits.size(); i++) {
        if (i > 0 && !(m_prereqUnits[i].flags & UNIT_OR_WITH_PREV)) {
            break;
        }
        if (count >= maxtmpls) {
            break;
        }
        tmpls[count++] = m_prereqUnits[i].unit;
    }
    return count;
}

//-----------------------------------------------------------------------------
const ThingTemplate* ProductionPrerequisite::getExistingBuildFacilityTemplate(const Player* player) const {
    DEBUG_ASSERTCRASH(player, ("player may not be null"));
    if (!m_prereqUnits.empty()) {
        std::array<Int, MAX_PREREQ> ownCount;
        Int cnt = calcNumPrereqUnitsOwned(player, ownCount);
        for (int i = 0; i < cnt; i++) {
            if (i > 0 && !(m_prereqUnits[i].flags & UNIT_OR_WITH_PREV)) {
                break;
            }
            if (ownCount[i]) {
                return m_prereqUnits[i].unit;
            }
        }
    }
    return nullptr;
}

//-----------------------------------------------------------------------------
Bool ProductionPrerequisite::isSatisfied(const Player* player) const {
    Int i;

    if (!player) {
        return false;
    }

    // gotta have all the prereq sciences.
    for (i = 0; i < m_prereqSciences.size(); i++) {
        if (!player->hasScience(m_prereqSciences[i])) {
            return false;
        }
    }

    // the player must have at least one instance of each prereq unit.
    std::array<Int, MAX_PREREQ> ownCount;
    Int cnt = calcNumPrereqUnitsOwned(player, ownCount);

    // fix up the "or" cases. (start at 1!)
    for (i = 1; i < cnt; i++) {
        if (m_prereqUnits[i].flags & UNIT_OR_WITH_PREV) {
            ownCount[i] += ownCount[i - 1];  // lump 'em together for prereq purposes
            ownCount[i - 1] = -1;  // flag for "ignore me"
        }
    }

    for (i = 0; i < cnt; i++) {
        if (ownCount[i] == -1) {  // the magic "ignore me" flag
            continue;
        }
        if (ownCount[i] == 0) {  // everything not ignored, is required
            return false;
        }
    }

    return true;
}

//-------------------------------------------------------------------------------------------------
/** Add a unit prerequisite, if 'orWithPrevious' is set then this unit is said
	* to be an alternate prereq to the previously added unit, otherwise this becomes
	* a new 'block' and is required in ADDITION to other entries.
	* Return FALSE if no space left to add unit */
//-------------------------------------------------------------------------------------------------
void ProductionPrerequisite::addUnitPrereq(AsciiString unit, Bool orUnitWithPrevious) {
    PrereqUnitRec info;
    info.name = unit;
    info.flags = orUnitWithPrevious ? UNIT_OR_WITH_PREV : 0;
    info.unit = nullptr;
    m_prereqUnits.push_back(info);
}

//-------------------------------------------------------------------------------------------------
/** Add a unit prerequisite, if 'orWithPrevious' is set then this unit is said
	* to be an alternate prereq to the previously added unit, otherwise this becomes
	* a new 'block' and is required in ADDITION to other entries.
	* Return FALSE if no space left to add unit */
//-------------------------------------------------------------------------------------------------
void ProductionPrerequisite::addUnitPrereq(const std::vector<AsciiString>& units) {
    Bool orWithPrevious = false;
    for (size_t i = 0; i < units.size(); ++i) {
        addUnitPrereq(units[i], orWithPrevious);
        orWithPrevious = true;
    }
}

//-------------------------------------------------------------------------------------------------
// returns an asciistring which is a list of all the prerequisites
// not satisfied yet
UnicodeString ProductionPrerequisite::getRequiresList(const Player* player) const {

    // if player is invalid, return empty string
    if (!player) {
        return UnicodeString::TheEmptyString;
    }

    UnicodeString requiresList = UnicodeString::TheEmptyString;

    // check the prerequired units
    std::array<Int, MAX_PREREQ> ownCount;
    Int cnt = calcNumPrereqUnitsOwned(player, ownCount);

    // GeneralsX @bugfix fnc12 15/12/2026 Each chain of "or" units (the units of one "Object =" line) is one
    // requirement: when none of them is owned, it names every unit of the chain, each display name once
    // ("A or B or C"), through AlternativeRequirementNames. EA named only the chain's last two units, so templates
    // of the same display name read "Arms Dealer or Arms Dealer" (owner's report, 15/12/2026). Requirements after
    // the first start on a new line, the science one too (EA put the line break after the second name, and lost it
    // before the science). The wording stays EA's (CONTROLBAR:OrRequirement, CONTROLBAR:GeneralsPromotion).
    Bool firstRequirement = true;
    Int chainStart = 0;
    while (chainStart < cnt) {
        Int chainEnd = chainStart + 1;
        while (chainEnd < cnt && (m_prereqUnits.at(chainEnd).flags & UNIT_OR_WITH_PREV)) {
            ++chainEnd;
        }

        Int chainOwnCount = 0;
        for (Int i = chainStart; i < chainEnd; ++i) {
            chainOwnCount += ownCount.at(i);
        }

        // we have an unfulfilled requirement
        if (chainOwnCount == 0) {
            AlternativeRequirementNames alternativeRequirementNames;
            for (Int i = chainStart; i < chainEnd; ++i) {
                const ThingTemplate* unit = m_prereqUnits.at(i).unit;
                if (unit) {
                    alternativeRequirementNames.add(unit->getDisplayName().str());
                }
            }

            // format name appropriately with 'returns' if necessary
            if (firstRequirement) {
                firstRequirement = false;
            } else {
                requiresList.concat(L"\n");
            }

            // add it to the list
            const UnicodeString orWord = TheGameText->fetch("CONTROLBAR:OrRequirement", nullptr);
            requiresList.concat(alternativeRequirementNames.text(orWord.str()).c_str());
        }
        chainStart = chainEnd;
    }

    Bool hasSciences = TRUE;
    // gotta have all the prereq sciences.
    for (size_t i = 0; i < m_prereqSciences.size(); i++) {
        if (!player->hasScience(m_prereqSciences[i])) {
            hasSciences = FALSE;
        }
    }

    if (hasSciences == FALSE) {
        if (firstRequirement) {
            firstRequirement = false;
        } else {
            requiresList.concat(L"\n");
        }
        requiresList.concat(TheGameText->fetch("CONTROLBAR:GeneralsPromotion", nullptr));
    }

    // return final list
    return requiresList;
}
