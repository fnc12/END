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

#include "GameClient/EditorTestMapPath.h"

#include "end_map/editor_test_map.h"

#include <algorithm>
#include <cctype>

bool EditorTestMapPath::isTestCopy(std::string_view mapPath) const {
    const std::size_t fileStart = mapPath.find_last_of("\\/");
    if (fileStart == std::string_view::npos) {
        return false;
    }
    std::string_view folder = mapPath.substr(0, fileStart);
    const std::size_t folderStart = folder.find_last_of("\\/");
    if (folderStart != std::string_view::npos) {
        folder = folder.substr(folderStart + 1);
    }
    const std::string_view testMapName = end_map::EditorTestMap::name;
    return std::equal(folder.begin(), folder.end(), testMapName.begin(), testMapName.end(), [](char left, char right) {
        return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right));
    });
}
