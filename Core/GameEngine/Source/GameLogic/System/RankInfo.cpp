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

// FILE: RankInfo.cpp /////////////////////////////////////////////////////////
// Created:   Steven Johnson, Sep 2002
// Desc:
//-----------------------------------------------------------------------------

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/INI.h"
#include "Common/Player.h"
#include "GameLogic/RankInfo.h"

RankInfoStore* TheRankInfoStore = nullptr;

//-----------------------------------------------------------------------------
RankInfo::~RankInfo() {}

//-----------------------------------------------------------------------------
RankInfoStore::~RankInfoStore() {
    Int level;
    for (level = 0; level < getRankLevelCount(); level++) {
        RankInfo* ri = m_rankInfos[level];
        deleteInstance(ri);
    }
    m_rankInfos.clear();
}

//-----------------------------------------------------------------------------
void RankInfoStore::init() {
    DEBUG_ASSERTCRASH(m_rankInfos.empty(), ("Hmm"));
    m_rankInfos.clear();
}

//-----------------------------------------------------------------------------
void RankInfoStore::reset() {
    // nope.
    //m_rankInfos.clear();

    for (RankInfoVec::iterator it = m_rankInfos.begin(); it != m_rankInfos.end(); /*++it*/) {
        RankInfo* ri = *it;
        if (ri) {
            Overridable* temp = ri->deleteOverrides();
            if (temp == nullptr) {
                // A level the map's INI added after the game's (defineRankInfo): gone with the map.
                it = m_rankInfos.erase(it);
            } else {
                ++it;
            }
        }
    }
}

//-----------------------------------------------------------------------------
Int RankInfoStore::getRankLevelCount() const {
    return m_rankInfos.size();
}

//-----------------------------------------------------------------------------
// note that level is 1...n, NOT 0...n-1
const RankInfo* RankInfoStore::getRankInfo(Int level) const {
    if (level >= 1 && level <= getRankLevelCount()) {
        const RankInfo* ri = m_rankInfos[level - 1];
        if (ri) {
            return (const RankInfo*)ri->getFinalOverride();
        }
    }
    return nullptr;
}

//-----------------------------------------------------------------------------
void RankInfoStore::friend_parseRankDefinition(INI* ini) {
    if (TheRankInfoStore) {
        Int rank = INI::scanInt(ini->getNextToken());

        static const FieldParse myFieldParse[] = {
            {"RankName", INI::parseAndTranslateLabel, nullptr, offsetof(RankInfo, m_rankName)},
            {"SkillPointsNeeded", INI::parseInt, nullptr, offsetof(RankInfo, m_skillPointsNeeded)},
            {"SciencesGranted", INI::parseScienceVector, nullptr, offsetof(RankInfo, m_sciencesGranted)},
            {"SciencePurchasePointsGranted",
             INI::parseUnsignedInt,
             nullptr,
             offsetof(RankInfo, m_sciencePurchasePointsGranted)},
            {nullptr, nullptr, nullptr, 0}};

        RankInfo* info = TheRankInfoStore->defineRankInfo(rank, ini->getLoadType());
        if (info == nullptr) {
            DEBUG_CRASH(("Rank %d is not the next one, nor one to override", rank));
            throw INI_INVALID_DATA;
        }
        ini->initFromINI(info, myFieldParse);
    }
}

//-----------------------------------------------------------------------------
RankInfo* RankInfoStore::defineRankInfo(Int rank, INILoadType loadType) {
    const Int nextRank = getRankLevelCount() + 1;
    if (loadType == INI_LOAD_CREATE_OVERRIDES) {
        if (rank < 1 || rank > nextRank) {
            return nullptr;
        }
        RankInfo* newInfo = newInstance(RankInfo);
        if (rank == nextRank) {
            // A level after the last: the map's own, removed by reset() (an override with nothing under it).
            newInfo->markAsOverride();
            m_rankInfos.push_back(newInfo);
            return newInfo;
        }
        RankInfo* info = m_rankInfos[rank - 1];
        if (!info) {
            deleteInstance(newInfo);
            return nullptr;
        }

        // copy data from final override to 'newInfo' as a set of initial default values
        info = (RankInfo*)(info->friend_getFinalOverride());

        *newInfo = *info;
        info->setNextOverride(newInfo);
        newInfo->markAsOverride();  // must do AFTER the copy
        return newInfo;
    }
    if (rank != nextRank) {
        return nullptr;
    }
    RankInfo* info = newInstance(RankInfo);
    m_rankInfos.push_back(info);
    return info;
}

//-----------------------------------------------------------------------------
void INI::parseRankDefinition(INI* ini) {
    RankInfoStore::friend_parseRankDefinition(ini);
}
