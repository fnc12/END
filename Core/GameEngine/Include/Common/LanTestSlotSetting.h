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

// GeneralsX @feature fnc12 13/12/2026 One item of -lanTestSlots, "faction:start:team" (Common/LanTest.h), as the host
// applies it to a slot. A field left empty or out is not set by the host: the slot keeps what its player chose, so
// "::1" puts a joining human on team 1 and leaves the army and the start to the human (the 2v2 bot room).
// Standalone (no engine types): Tests/Catch2/lan_test_slot_setting_tests.cpp.

#pragma once

#include <optional>
#include <string>

struct LanTestSlotSetting {
    std::optional<std::string> faction;  // "FactionAmerica", "Random", "Observer" (any case)
    std::optional<int> startPosition;  // 0-based; -1: random (the item's 0)
    std::optional<int> team;  // 0-based; -1: no team (the item's 0)

    bool isObserver() const;
};
