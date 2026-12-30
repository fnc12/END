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

#include "Common/SaveGameReadFailureMessage.h"

#include <format>

std::string SaveGameReadFailureMessage::text(std::string_view endVersion, std::string_view blockName) const {
    if (endVersion.empty()) {
        return std::format("This save was made by a build before END 0.1.0 and its part '{}' cannot be read by this "
                           "version of END.",
                           blockName);
    }
    return std::format("This save was made by {} and its part '{}' cannot be read by this version of END.",
                       endVersion,
                       blockName);
}
