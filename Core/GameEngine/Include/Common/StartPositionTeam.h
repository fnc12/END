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

// The team a map object owned by a start position (originalOwner "teamStart<N>", Common/StartPositionOwner.h) goes to
// at map load (GameLogic::startNewGame): the default team of the player who starts at N in this multiplayer or
// skirmish game, when the object is for that player's side (its objectForSide, Common/StartPositionSideRule.h).
// No team when nobody starts there or the object is for another side, and the object is left out.
// The property is read only for these objects, so the name keys of every other map stay as they were.

#pragma once

#include "Lib/BaseType.h"

class Dict;
class GameInfo;
class Player;
class PlayerList;
class StartPositionSideRule;
class Team;

class StartPositionTeam {
  public:
    // gameInfo: the game's slots and their start positions, null outside a multiplayer or skirmish game.
    StartPositionTeam(const GameInfo* gameInfo,
                      PlayerList& playerList,
                      const StartPositionSideRule& startPositionSideRule);

    // The team for a map object owned by start position `startPosition` (0-based) with the properties
    // `mapObjectProperties`, or null when the object is left out.
    Team* teamFor(Int startPosition, const Dict& mapObjectProperties) const;

  private:
    // The player who starts at `startPosition` (0-based), or null when nobody starts there.
    Player* playerAt(Int startPosition) const;

    const GameInfo* gameInfo = nullptr;
    PlayerList& playerList;
    const StartPositionSideRule& startPositionSideRule;
};
