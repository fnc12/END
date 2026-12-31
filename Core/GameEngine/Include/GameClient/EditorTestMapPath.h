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

// Whether a map path of the map cache is the END Editor's Play test copy (end_map/editor_test_map.h), which the map
// dialogs do not list. Standalone (no engine types): Tests/Catch2/editor_test_map_path_tests.cpp.

#pragma once

#include <string_view>

class EditorTestMapPath {
  public:
    // The map file is in a folder named __EditorTest (in any case, with / or \ between folders), as the editor writes
    // it: <Maps>/__EditorTest/__EditorTest.endmap.
    bool isTestCopy(std::string_view mapPath) const;
};
