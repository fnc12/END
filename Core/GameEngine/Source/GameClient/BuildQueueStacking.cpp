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

// GeneralsX @feature fnc12 15/12/2026 The control bar's build queue stacks the same unit (GameClient/BuildQueueStacking.h).

#include "GameClient/BuildQueueStacking.h"

std::size_t BuildQueueStacking::add(std::vector<BuildQueueStack>& stacks,
                                    std::optional<unsigned int> unitTemplateId) const {
    if (unitTemplateId.has_value() && !stacks.empty() && stacks.back().unitTemplateId == unitTemplateId &&
        stacks.back().count < maxStackCount) {
        ++stacks.back().count;
        return stacks.size() - 1;
    }
    BuildQueueStack buildQueueStack;
    buildQueueStack.unitTemplateId = unitTemplateId;
    buildQueueStack.count = 1;
    stacks.push_back(buildQueueStack);
    return stacks.size() - 1;
}

std::wstring BuildQueueStacking::countText(int count) const {
    if (count <= 1) {
        return std::wstring();
    }
    return L"x" + std::to_wstring(count);
}
