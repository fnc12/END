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

#include "Common/EndVersionText.h"

std::string EndVersionText::text(std::string_view version, std::string_view shortHash, bool uncommittedChanges) const {
    std::string result = "END ";
    result.append(version.empty() ? std::string_view("0.0.0") : version);
    if (!shortHash.empty()) {
        result.append(" (");
        if (uncommittedChanges) {
            result.push_back('~');
        }
        result.append(shortHash);
        result.push_back(')');
    }
    return result;
}
