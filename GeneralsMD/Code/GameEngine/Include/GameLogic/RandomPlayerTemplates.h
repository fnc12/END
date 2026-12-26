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

#pragma once

#include "Lib/BaseType.h"

#include <vector>

class ChallengeGenerals;
class PlayerTemplateStore;

// The factions a random faction pick takes at the start of a game (PlayerTemplate indexes, in the store's order): the
// ones with a starting building, only the old factions (Generals' own) when the game wants only those, and no general
// that starts locked (by the challenge generals, and never the boss general).
class RandomPlayerTemplates {
  public:
    // challengeGenerals: the client's challenge generals, null when there are none (the logic must not need them).
    RandomPlayerTemplates(const PlayerTemplateStore& playerTemplateStore, const ChallengeGenerals* challengeGenerals);

    std::vector<Int> find(Bool oldFactionsOnly) const;

  private:
    const PlayerTemplateStore& playerTemplateStore;
    const ChallengeGenerals* challengeGenerals = nullptr;
};
