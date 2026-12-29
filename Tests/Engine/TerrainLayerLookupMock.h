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

#include "GameLogic/Pathfinder/TerrainLayerLookup.h"

#include <ostream>
#include <variant>
#include <vector>

// TerrainLayerLookup for the tests: records every call in `calls`; the answer is its public field.
class TerrainLayerLookupMock final : public TerrainLayerLookup {
  public:
    struct GetLayerForDestinationCall {
        Coord3D destination = {0.0f, 0.0f, 0.0f};

        bool operator==(const GetLayerForDestinationCall&) const = default;
    };

    using Call = std::variant<GetLayerForDestinationCall>;

    std::vector<Call> calls;

    // Every place is on the ground unless a test says otherwise.
    PathfindLayerEnum layer = LAYER_GROUND;

    PathfindLayerEnum getLayerForDestination(const Coord3D& destination) override;
};

// A call with its destination, so a failed check of the call list prints it.
std::ostream& operator<<(std::ostream& stream, const TerrainLayerLookupMock::Call& call);
