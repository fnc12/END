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

#include "Lib/BaseType.h"

// Whether a unit following a waypoint path has already passed its current waypoint (owner's playtest, 28.12: a wave
// that fought past a waypoint walked back to it before going on). The unit is past the waypoint when it stands ahead
// of it towards the next one and nearer the segment from it to the next than the segment that led to it. Logic code
// (runs in every player's game): deterministic, no state.
class PathWaypointPassRule {
  public:
    // position: the unit's place on the path (its own position less its offset in its group); priorWaypoint: the
    // waypoint before the current one, nullptr at the path's first; nextWaypoint: the one after it.
    bool hasPassed(const Coord2D& position,
                   const Coord2D* priorWaypoint,
                   const Coord2D& currentWaypoint,
                   const Coord2D& nextWaypoint) const;

  private:
    // The squared distance from the point to the segment from start to end.
    Real squaredDistanceToSegment(const Coord2D& point, const Coord2D& start, const Coord2D& end) const;
};
