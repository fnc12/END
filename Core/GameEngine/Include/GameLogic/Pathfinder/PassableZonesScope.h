/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

#include "GameLogic/Pathfinder/PathfindZoneManager.h"

/// END @bugfix fnc12 17/12/2026 The zone blocks a search marks passable (along its hierarchical path) stay so
/// only while that search runs: when the scope ends every block is passable again. The marks are not saved, and
/// straight line walks outside a search read them (Pathfinder::mayLineWalkEnter), so a mark left behind made a game
/// loaded from a save go on differently from the saved one once ground units got hierarchical paths.
class PassableZonesScope {
  public:
    explicit PassableZonesScope(PathfindZoneManager& pathfindZoneManager) : pathfindZoneManager(pathfindZoneManager) {}

    PassableZonesScope(const PassableZonesScope&) = delete;
    PassableZonesScope& operator=(const PassableZonesScope&) = delete;

    ~PassableZonesScope() {
        this->pathfindZoneManager.setAllPassable();
    }

  private:
    PathfindZoneManager& pathfindZoneManager;
};
