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

#include "Common/LanTestSlotSetting.h"

#include <cctype>

bool LanTestSlotSetting::isObserver() const {
    if (!faction.has_value()) {
        return false;
    }
    constexpr std::string_view observer = "observer";
    if (faction->size() != observer.size()) {
        return false;
    }
    for (std::size_t index = 0; index < observer.size(); ++index) {
        if (std::tolower(static_cast<unsigned char>(faction->at(index))) != observer.at(index)) {
            return false;
        }
    }
    return true;
}
