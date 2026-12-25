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

class ThingTemplate;

// -testMapListObjects (Common/TestMap.h): the texts the player reads about an object's template, and whether each one
// was found in the game's or the map's strings: "TEST_MAP list_text object=... template=... field=... label=...
// found=yes|no". display_name: the template's DisplayName as the hover tooltip shows it (InGameUI), translated when the
// INI was read, so its label is gone and a missing one shows as "MISSING: '<label>'" (the owner's playtest of
// 08/12/2026: the shipyard's and the ships' tooltips). Each button of its command set: the button's text and tooltip
// (ControlBar fetches them when it shows them), and the name of the upgrade it buys. With followBuilds, the same for
// each unit a build button makes (the shipyard's ships, listed under the shipyard's object id though none is built
// yet). Read only.
class TestMapTemplateTextReport {
  public:
    void print(UnsignedInt objectId, const ThingTemplate& thingTemplate, Bool followBuilds) const;
};
