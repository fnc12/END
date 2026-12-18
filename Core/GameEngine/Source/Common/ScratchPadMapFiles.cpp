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

// END @bugfix fnc12 18/12/2026 The save directory's scratch pad maps (Common/ScratchPadMapFiles.h).

#include "Common/ScratchPadMapFiles.h"

#include <algorithm>
#include <array>
#include <cctype>

bool ScratchPadMapFiles::isScratchPadMap(std::string_view fileName) const {
    static constexpr std::array<std::string_view, 2> extensions{".map", ".endmap"};
    const std::string_view::size_type dotPosition = fileName.rfind('.');
    if (dotPosition == std::string_view::npos) {
        return false;
    }
    const std::string_view extension = fileName.substr(dotPosition);
    return std::any_of(extensions.begin(), extensions.end(), [extension](std::string_view scratchPadExtension) {
        return std::equal(extension.begin(),
                          extension.end(),
                          scratchPadExtension.begin(),
                          scratchPadExtension.end(),
                          [](char left, char right) {
                              return std::tolower(static_cast<unsigned char>(left)) == right;
                          });
    });
}
