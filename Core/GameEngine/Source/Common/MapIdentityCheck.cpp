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

#include "Common/MapIdentityCheck.h"

#include "Common/MapIdentityRecord.h"
#include "Common/MapIdentitySources.h"

#include <utility>

MapIdentityCheck::MapIdentityCheck(const MapIdentitySources& mapIdentitySources) :
    mapIdentitySources(mapIdentitySources) {}

MapIdentityCheck::Action
MapIdentityCheck::check(std::string_view mapPath, State& state, const MapIdentityRecord* stored) const {
    if (state.checked) {
        return Action::keep;
    }
    state.checked = true;
    std::vector<MapFileStamp> sources = this->mapIdentitySources.stamps(mapPath);
    if (!state.sources.empty() && state.sources == sources) {
        return Action::keep;
    }
    state.sources = std::move(sources);
    // Computed in an earlier run from the same files.
    if (stored != nullptr && stored->sources == state.sources) {
        return Action::takeStored;
    }
    return Action::compute;
}
