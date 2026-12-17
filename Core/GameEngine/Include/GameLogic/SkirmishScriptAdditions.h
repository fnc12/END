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

#include "Common/AsciiString.h"
#include "Common/Dict.h"

#include <utility>
#include <vector>

class ScriptGroup;
class SidesList;

// GeneralsX @feature fnc12 06/12/2026 Skirmish scripts of a map marked as additions (END-SHIPYARD-DESIGN.md 10.6, a
// tentative decision). A map whose skirmish sides have scripts of their own normally replaces the stock
// SkirmishScripts.scb. When every such script is in a group whose name starts with "[END additions]", the stock
// scripts load as for a map without scripts and these groups (each on its own side) and the map's teams are added on
// top of them, so a map can add computer player behaviour (building ships) without replacing the stock behaviour.
class SkirmishScriptAdditions {
  public:
    ~SkirmishScriptAdditions();

    // Takes copies of the marked groups and the map's skirmish teams when every skirmish script of the map is marked;
    // FALSE (and nothing taken) when not.
    Bool collect(SidesList& sidesList);

    // After the stock scripts are loaded: each group appended to its side's scripts, each map team its side has added
    // unless the stock scripts have a team of that name.
    void apply(SidesList& sidesList);

  private:
    Bool isAdditionsGroup(const ScriptGroup& scriptGroup) const;

    std::vector<std::pair<AsciiString, ScriptGroup*>> groups;  // player name, the group's copy (owned)
    std::vector<Dict> teams;
    Bool active = FALSE;
};
