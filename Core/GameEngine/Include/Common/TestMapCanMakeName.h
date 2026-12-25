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

#include "Common/BuildAssistant.h"

#include <string_view>

// Whether an object can make a unit, in the words of the TEST_MAP lines: BuildAssistant::canMakeUnit's answer (what the
// control bar greys a build button out by, with Player::canBuild's prerequisites). Pure.
class TestMapCanMakeName {
  public:
    std::string_view nameOf(CanMakeType canMakeType) const;
};
