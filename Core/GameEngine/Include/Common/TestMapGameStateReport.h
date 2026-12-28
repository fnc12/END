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

#include <string>

// -headless (Common/TestMap.h): the state a test map's scripts and map.ini can be
// checked by, printed before the result line: each player's money (and the money its score counts
// as earned), what its score counts as built and spent, its rank, general's points and bought general's powers, the ColorTint of the drawables (one line per tinted object type) and, in Zero Hour,
// the oil derrick income displays, the superweapon countdowns and the live deposit table. Read only.
class Player;

class TestMapGameStateReport {
  public:
    void print() const;

  private:
    // The general's powers the player has that cost general's points (bought, not given by a rank): their science
    // names separated by ';', "-" for none.
    std::string boughtPowers(const Player& player) const;
};
