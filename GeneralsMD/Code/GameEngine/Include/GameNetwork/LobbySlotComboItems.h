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

#pragma once

#include "Lib/BaseType.h"

#include <vector>

class ChallengeGenerals;
class GameInfo;
class LobbySlotRules;
class PlayerTemplateStore;

// What a lobby slot's faction and team lists offer, as the item data of their combo boxes (GameNetwork/GUIUtil.h):
// the lists the lobbies always had, without what the map's slot rules (LobbySlotRules) do not offer the slot.
class LobbySlotComboItems {
  public:
    // challengeGenerals: the generals a player has to unlock first (TheChallengeGenerals); none when absent.
    LobbySlotComboItems(const PlayerTemplateStore& playerTemplateStore,
                        const ChallengeGenerals* challengeGenerals,
                        const LobbySlotRules& lobbySlotRules);

    // PLAYERTEMPLATE_RANDOM, one PlayerTemplate index per side a player may choose (USA, China, GLA, the generals),
    // and PLAYERTEMPLATE_OBSERVER when observers are allowed.
    std::vector<Int> playerTemplateItems(const GameInfo& gameInfo, Int slotIndex, Bool allowObservers) const;

    // -1 (no team), then the teams from 0.
    std::vector<Int> teamItems(Int slotIndex) const;

  private:
    const PlayerTemplateStore& playerTemplateStore;
    const ChallengeGenerals* challengeGenerals = nullptr;
    const LobbySlotRules& lobbySlotRules;
};
