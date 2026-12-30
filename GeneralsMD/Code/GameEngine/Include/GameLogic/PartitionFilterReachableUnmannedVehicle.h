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

#include "GameLogic/PartitionManager.h"

class Team;
class UnmannedVehicleReach;

// The unmanned vehicles a team's infantry can walk up to and take over (UnmannedVehicleReach), for the script action
// TEAM_CAPTURE_NEAREST_UNOWNED_FACTION_UNIT (the skirmish team "Alert Capture Neutrals"): it sent its rebel to the shore
// nearest a gunboat whose crew Jarmen Kell had shot, and he ran on the spot there (the owner's playtest of Bay of Pigs,
// 30/12/2026). A team with no infantry is not filtered.
class PartitionFilterReachableUnmannedVehicle : public PartitionFilter {
  public:
    PartitionFilterReachableUnmannedVehicle(Team& team, const UnmannedVehicleReach& unmannedVehicleReach);

    Bool allow(Object* otherObject) override;

#if defined(RTS_DEBUG)
    const char* debugGetName() override;
#endif

  private:
    Team& team;
    const UnmannedVehicleReach& unmannedVehicleReach;
};
