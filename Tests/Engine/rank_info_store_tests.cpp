/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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


// RankInfoStore (GameLogic/RankInfo.h): the general's levels of the game's Rank.ini and of a map's INI (its Rank
// blocks change a level of the game or add the next ones, for its game only; the game's reset takes them away). One
// test case per function, a section per branch. The store is made alone (no subsystem list); a level is filled as
// INI::initFromINI would, through its fields.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/INI.h"
#include "GameLogic/RankInfo.h"

namespace {
    // The store with the game's two levels: 0 and 800 skill points.
    struct GameRanks {
        RankInfoStore rankInfoStore;

        GameRanks() {
            this->rankInfoStore.init();
            this->defined(1, INI_LOAD_OVERWRITE).m_skillPointsNeeded = 0;
            this->defined(2, INI_LOAD_OVERWRITE).m_skillPointsNeeded = 800;
        }

        RankInfo& defined(Int rank, INILoadType loadType) {
            RankInfo* rankInfo = this->rankInfoStore.defineRankInfo(rank, loadType);
            REQUIRE(rankInfo != nullptr);
            return *rankInfo;
        }

        Int skillPointsNeeded(Int rank) const {
            const RankInfo* rankInfo = this->rankInfoStore.getRankInfo(rank);
            REQUIRE(rankInfo != nullptr);
            return rankInfo->m_skillPointsNeeded;
        }
    };
}  // namespace

TEST_CASE("RankInfoStore", "[defineRankInfo]") {
    GameRanks gameRanks;

    SECTION("the game's INI: the next level, in order") {
        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 2);
        CHECK(gameRanks.skillPointsNeeded(2) == 800);
    }
    SECTION("the game's INI: a level out of order is refused") {
        CHECK(gameRanks.rankInfoStore.defineRankInfo(4, INI_LOAD_OVERWRITE) == nullptr);
        CHECK(gameRanks.rankInfoStore.defineRankInfo(2, INI_LOAD_OVERWRITE) == nullptr);
        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 2);
    }
    SECTION("a map's INI: a level of the game changed, the game's own kept under it") {
        RankInfo& mapRank = gameRanks.defined(2, INI_LOAD_CREATE_OVERRIDES);
        CHECK(mapRank.m_skillPointsNeeded == 800);  // the game's values to start from
        mapRank.m_skillPointsNeeded = 100;

        CHECK(mapRank.isOverride());
        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 2);
        CHECK(gameRanks.skillPointsNeeded(2) == 100);
    }
    SECTION("a map's INI: the level after the last is added") {
        RankInfo& mapRank = gameRanks.defined(3, INI_LOAD_CREATE_OVERRIDES);
        mapRank.m_skillPointsNeeded = 1500;

        CHECK(mapRank.isOverride());
        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 3);
        CHECK(gameRanks.skillPointsNeeded(3) == 1500);
        CHECK(gameRanks.skillPointsNeeded(2) == 800);
    }
    SECTION("a map's INI: a level past the next or below 1 is refused") {
        CHECK(gameRanks.rankInfoStore.defineRankInfo(4, INI_LOAD_CREATE_OVERRIDES) == nullptr);
        CHECK(gameRanks.rankInfoStore.defineRankInfo(0, INI_LOAD_CREATE_OVERRIDES) == nullptr);
        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 2);
    }
}

TEST_CASE("RankInfoStore", "[reset]") {
    GameRanks gameRanks;

    SECTION("the levels a map changed and added: the game's again") {
        gameRanks.defined(2, INI_LOAD_CREATE_OVERRIDES).m_skillPointsNeeded = 100;
        gameRanks.defined(3, INI_LOAD_CREATE_OVERRIDES).m_skillPointsNeeded = 230;
        gameRanks.defined(4, INI_LOAD_CREATE_OVERRIDES).m_skillPointsNeeded = 390;

        gameRanks.rankInfoStore.reset();

        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 2);
        CHECK(gameRanks.skillPointsNeeded(1) == 0);
        CHECK(gameRanks.skillPointsNeeded(2) == 800);
        CHECK(gameRanks.rankInfoStore.getRankInfo(3) == nullptr);
    }
    SECTION("a map that changed no level: the game's as they were") {
        gameRanks.rankInfoStore.reset();

        CHECK(gameRanks.rankInfoStore.getRankLevelCount() == 2);
        CHECK(gameRanks.skillPointsNeeded(2) == 800);
    }
}
