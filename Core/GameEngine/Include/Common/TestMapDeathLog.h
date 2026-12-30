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

class DamageInfo;
class Object;
class TestMapPlayerName;
struct TestMapDeath;

// -testMapDeathLog (Common/TestMap.h): one line for each death of the game, "TEST_MAP death frame=... victim=...
// template=... owner=... killer=... killer_template=... x=... y=... killer_owner=... cost=... under_construction=...",
// from Object::onDie (the dying object, its killer from the damage's source, the killer's player, what the dying object
// cost its player and whether it was still being built: what a cash bounty pays by). Read only.
class TestMapDeathLog {
  public:
    explicit TestMapDeathLog(const TestMapPlayerName& testMapPlayerName);

    // The line of this death.
    void print(const Object& object, const DamageInfo& damageInfo) const;

    // The line of a death, with its newline.
    std::string line(const TestMapDeath& testMapDeath) const;

  private:
    const TestMapPlayerName& testMapPlayerName;
};
