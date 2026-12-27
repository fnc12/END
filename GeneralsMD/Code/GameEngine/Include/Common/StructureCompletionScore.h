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

#include <cstdint>

// What the score of a structure's player counts when the structure is completed
// (Player::onStructureConstructionComplete).
enum class StructureCompletionScore : std::uint8_t {
    // A structure built: counted as built, and its cost as money spent.
    builtAndPaid = 0,
    // A structure made for nothing (the END triggers' object.create): counted as built, no money spent.
    builtFree = 1,
    // A structure rebuilt (a GLA hole rebuilding its building): neither.
    notCounted = 2,
};
