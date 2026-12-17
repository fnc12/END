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

#include "Common/GameType.h"
#include "WWMath/vector3.h"

class Drawable;

// GeneralsX @feature fnc12 06/12/2026 Picking a structure by its geometry (END-SHIPYARD-DESIGN.md 10.9). The mouse picks
// what the ray hits of the drawables' models (W3DView::pickDrawable); a building whose model is partly translucent (the
// tech shipyard's hangar) was only picked on its roof, and the capture cursor was lost on its walls. When the ray hits
// no model, a selectable structure whose geometry (its footprint as the object's geometry gives it, up to its height)
// the ray passes through is picked, the one nearest the camera. Client only: the game's logic is not touched.
class StructureGeometryPick {
  public:
    StructureGeometryPick(const Vector3& rayStart, const Vector3& rayEnd);

    // The nearest selectable structure the ray passes through, or null.
    Drawable* nearest() const;

  private:
    // Where along the ray (0 at its start, 1 at its end) it enters the drawable's geometry; FALSE when it misses.
    Bool entry(const Drawable& drawable, Real& fraction) const;

    const Vector3 rayStart;
    const Vector3 rayEnd;
};
