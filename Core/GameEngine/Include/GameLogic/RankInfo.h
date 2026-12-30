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

// FILE: RankInfo.h ////////////////////////////////////////////////////////////////////////////////
// Author: Steven Johnson, Sep 2002
// Desc:   RankInfo descriptions
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "Common/INI.h"
#include "Common/Science.h"
#include "Common/UnicodeString.h"
#include "Common/STLTypedefs.h"

class Player;

//-------------------------------------------------------------------------------------------------
class RankInfo : public Overridable {
    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(RankInfo, "RankInfo");

  public:
    UnicodeString m_rankName;
    Int m_skillPointsNeeded = 0;
    Int m_sciencePurchasePointsGranted = 0;
    ScienceVec m_sciencesGranted;
};
//EMPTY_DTOR(RankInfo)

//-------------------------------------------------------------------------------------------------
class RankInfoStore : public SubsystemInterface {
  public:
    ~RankInfoStore() override;

  public:
    void init() override;
    void reset() override;
    void update() override {}

    Int getRankLevelCount() const;

    // note that level is 1...n, NOT 0...n-1
    const RankInfo* getRankInfo(Int level) const;

    static void friend_parseRankDefinition(INI* ini);

    // The level a Rank block of an INI fills: of the game's INI (INI_LOAD_OVERWRITE, Rank.ini) the next level, in order;
    // of a map's INI (INI_LOAD_CREATE_OVERRIDES) an override of a level, the game's values to start from, or the level
    // after the last, added for the map's game only. Both are overrides: reset() takes them away when the game ends.
    // Null for a level the INI may not define (out of order, past the next, below 1).
    RankInfo* defineRankInfo(Int rank, INILoadType loadType);

  private:
    typedef std::vector<RankInfo*> RankInfoVec;
    RankInfoVec m_rankInfos;
};

extern RankInfoStore* TheRankInfoStore;
