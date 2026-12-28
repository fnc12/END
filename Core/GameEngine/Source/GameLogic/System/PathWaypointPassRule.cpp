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


#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/PathWaypointPassRule.h"

bool PathWaypointPassRule::hasPassed(const Coord2D& position,
                                     const Coord2D* priorWaypoint,
                                     const Coord2D& currentWaypoint,
                                     const Coord2D& nextWaypoint) const {
    const Real aheadX = nextWaypoint.x - currentWaypoint.x;
    const Real aheadY = nextWaypoint.y - currentWaypoint.y;
    const Real along = (position.x - currentWaypoint.x) * aheadX + (position.y - currentWaypoint.y) * aheadY;
    if (along <= 0.0f) {
        return false;
    }
    if (priorWaypoint == nullptr) {
        return true;
    }
    return this->squaredDistanceToSegment(position, currentWaypoint, nextWaypoint) <=
           this->squaredDistanceToSegment(position, *priorWaypoint, currentWaypoint);
}

Real PathWaypointPassRule::squaredDistanceToSegment(const Coord2D& point,
                                                    const Coord2D& start,
                                                    const Coord2D& end) const {
    const Real segmentX = end.x - start.x;
    const Real segmentY = end.y - start.y;
    const Real squaredLength = segmentX * segmentX + segmentY * segmentY;
    Real fraction = 0.0f;
    if (squaredLength > 0.0f) {
        fraction = ((point.x - start.x) * segmentX + (point.y - start.y) * segmentY) / squaredLength;
        if (fraction < 0.0f) {
            fraction = 0.0f;
        } else if (fraction > 1.0f) {
            fraction = 1.0f;
        }
    }
    const Real offsetX = point.x - (start.x + fraction * segmentX);
    const Real offsetY = point.y - (start.y + fraction * segmentY);
    return offsetX * offsetX + offsetY * offsetY;
}
