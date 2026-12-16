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

// GeneralsX @feature fnc12 15/12/2026 The control bar's build queue stacks the same unit (owner's playtest, 15/12/2026:
// five Rangers in a row were five identical icons). ControlBar::populateBuildQueue walks the production queue as EA did
// and asks this class which icon each entry goes into: the last icon when it shows the same unit, else a new one. An
// icon of several entries shows their count; a click on it cancels the last of them (the in-production entry, the
// queue's first, is cancelled only when it is alone in its icon). Only the drawing and the click's target change: the
// queue in the logic and its order stay EA's. Standalone (no engine types): Tests/Catch2/build_queue_stacking_tests.cpp.
// GeneralsX @feature fnc12 16/12/2026 The queue is limited by money only now (ProductionUpdate's
// productionQueueEntriesGuard): an icon holds at most maxStackCount entries (owner, 16/12/2026: three digits fit the
// icon, four do not), the next one of the same unit starts a new icon. The control bar shows the first
// MAX_BUILD_QUEUE_BUTTONS icons; the entries after them are built in their turn and come into view as the icons before them empty.

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "GameClient/BuildQueueStack.h"

class BuildQueueStacking {
  public:
    // The most entries one icon shows: "x999".
    static constexpr int maxStackCount = 999;

    // The next entry of the production queue (unitTemplateId: its unit's ThingTemplate id, none for an upgrade) joins
    // the last of stacks when that shows the same unit and holds fewer than maxStackCount, else it starts a new stack. Returns the index of its stack.
    std::size_t add(std::vector<BuildQueueStack>& stacks, std::optional<unsigned int> unitTemplateId) const;

    // The text on an icon of count entries: "x5"; empty for a single entry.
    std::wstring countText(int count) const;
};
