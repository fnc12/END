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

#include <functional>

class ThingTemplate;

// GeneralsX @feature fnc12 02/12/2026 One row of the live deposit table (LiveDepositTable.h): an object
// type with an AutoDepositUpdate, the DepositAmount of its INI data and the amount it pays now.
struct LiveDepositEntry {
    // GeneralsX @refactor fnc12 02/12/2026 A reference: an entry always has its type.
    std::reference_wrapper<const ThingTemplate> thingTemplate;

    Int iniAmount = 0;

    Int amount = 0;
};
