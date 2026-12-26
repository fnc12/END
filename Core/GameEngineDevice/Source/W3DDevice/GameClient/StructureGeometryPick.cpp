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

#include "W3DDevice/GameClient/StructureGeometryPick.h"

#include "Common/Geometry.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameLogic/Object.h"

#include <algorithm>
#include <array>
#include <cmath>

StructureGeometryPick::StructureGeometryPick(const Vector3& rayStart, const Vector3& rayEnd) :
    rayStart(rayStart), rayEnd(rayEnd) {}

Drawable* StructureGeometryPick::nearest() const {
    if (TheGameClient == nullptr) {
        return nullptr;
    }
    Drawable* best = nullptr;
    Real bestFraction = 2.0f;
    for (Drawable* drawable = TheGameClient->getDrawableList(); drawable != nullptr;
         drawable = drawable->getNextDrawable()) {
        if (!drawable->isKindOf(KINDOF_STRUCTURE) || !drawable->isKindOf(KINDOF_SELECTABLE) ||
            drawable->isKindOf(KINDOF_IGNORED_IN_GUI)) {
            continue;
        }
        if (drawable->isDrawableEffectivelyHidden() || drawable->getFullyObscuredByShroud()) {
            continue;
        }
        const Object* object = drawable->getObject();
        if (object == nullptr || object->isEffectivelyDead() || !object->isSelectable()) {
            continue;
        }
        Real fraction = 0.0f;
        if (entry(*drawable, fraction) && fraction < bestFraction) {
            bestFraction = fraction;
            best = drawable;
        }
    }
    return best;
}

// The ray in the object's own space (its position the origin, its facing the x axis) against the box (or the
// cylinder's bounding square: a box geometry is what buildings use) from the ground to the geometry's height: the
// slab test.
Bool StructureGeometryPick::entry(const Drawable& drawable, Real& fraction) const {
    const Object& object = *drawable.getObject();
    const GeometryInfo& geometry = object.getGeometryInfo();
    const Coord3D& position = *object.getPosition();
    const Real angle = object.getOrientation();
    const Real cosine = std::cos(angle);
    const Real sine = std::sin(angle);

    const Real startX = rayStart.X - position.x;
    const Real startY = rayStart.Y - position.y;
    const Real directionX = rayEnd.X - rayStart.X;
    const Real directionY = rayEnd.Y - rayStart.Y;

    const std::array<Real, 3> start = {startX * cosine + startY * sine,
                                       -startX * sine + startY * cosine,
                                       rayStart.Z - position.z};
    const std::array<Real, 3> direction = {directionX * cosine + directionY * sine,
                                           -directionX * sine + directionY * cosine,
                                           rayEnd.Z - rayStart.Z};
    const Real majorRadius = geometry.getMajorRadius();
    const Real minorRadius = geometry.getGeomType() == GEOMETRY_BOX ? geometry.getMinorRadius() : majorRadius;
    const std::array<Real, 3> low = {-majorRadius, -minorRadius, 0.0f};
    const std::array<Real, 3> high = {majorRadius, minorRadius, geometry.getMaxHeightAbovePosition()};

    Real enter = 0.0f;
    Real leave = 1.0f;
    for (std::size_t axis = 0; axis < start.size(); ++axis) {
        if (std::fabs(direction.at(axis)) < 1.0e-6f) {
            if (start.at(axis) < low.at(axis) || start.at(axis) > high.at(axis)) {
                return FALSE;
            }
            continue;
        }
        // Not "near" and "far": windows.h defines both as macros.
        Real slabEnter = (low.at(axis) - start.at(axis)) / direction.at(axis);
        Real slabLeave = (high.at(axis) - start.at(axis)) / direction.at(axis);
        if (slabEnter > slabLeave) {
            std::swap(slabEnter, slabLeave);
        }
        enter = std::max(enter, slabEnter);
        leave = std::min(leave, slabLeave);
        if (enter > leave) {
            return FALSE;
        }
    }
    fraction = enter;
    return TRUE;
}
