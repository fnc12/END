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

#include <string>
#include <string_view>

class Player;
class TestMapPlayerName;

// The players of a -testMap skirmish (Common/TestMap.h), once the map has loaded: "TEST_MAP slot index=...
// player_index=... player_name=... faction=... controller=human|computer difficulty=... ai=... team=... local=yes|no", one
// line for each player of a game slot, then "TEST_MAP slot_start index=... start=..." its start position (and
// "TEST_MAP slot_money ..." what it starts with, "TEST_MAP slot_radar index=... radar=yes|no" whether its radar shows,
// as the game decides it for the local player: forced on, or a radar of its own and not hidden). The names
// the result and death lines give (-testMapResult, -testMapDeathLog), and what the game made of -testMapTeam,
// -testMapAIDifficulty and a map's slot rules. Read only.
class TestMapPlayerReport {
  public:
    explicit TestMapPlayerReport(const TestMapPlayerName& testMapPlayerName);

    // The lines of the players.
    void print() const;

    // The difficulty= of a player: easy, medium or hard (GameDifficulty) for a computer, "-" for a human or a value
    // that is none of the three.
    std::string_view difficultyName(Bool computer, Int difficulty) const;

    // The ai= of a player: the class of its computer's AI, AISkirmishPlayer (the skirmish AI) or AIPlayer (a plain one,
    // as a map-controlled slot gets), "-" for a human.
    std::string_view aiName(bool computer, bool skirmishAI) const;

    // The team= of a game slot's team number: 1 to 4 as the lobby shows them, "-" for no team (-1).
    std::string teamName(Int teamNumber) const;

    // The start= of a game slot's start position: 1 to 8 as the lobby shows them, "-" for none (-1: a slot that
    // starts at none by the map's slot rules).
    std::string startPositionName(Int startPosition) const;

    // Whether the player's radar shows (localPlayerHasRadar's rule, for any player): forced on (an observer, a script's
    // RADAR_FORCE_ENABLE, a map's rule radar = on) or a radar of its own that is not hidden. No radar without TheRadar.
    bool showsRadar(const Player& player) const;

  private:
    const TestMapPlayerName& testMapPlayerName;
};
