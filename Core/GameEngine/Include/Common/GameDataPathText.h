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

// GeneralsX @feature fnc12 10/12/2026 Paths as text, the way the Zero Hour data classes pass them (UTF-8, "/" or "\\"
// between folders, Common/GameDataSystem.h): joining, the folder a path is in, the last name. Standalone.

#pragma once

#include <string>
#include <string_view>

class GameDataPathText {
  public:
    // folder + "/" + name ("\\" when the folder is written with "\\" only; no second separator when it ends with one).
    std::string join(std::string_view folder, std::string_view name) const;

    // Without the separators at the end ("/" itself stays).
    std::string withoutTrailingSeparator(std::string_view path) const;

    // The folder the path is in; empty when it has none ("/games" is in "/", "games" in nothing).
    std::string parent(std::string_view path) const;

    // The last name of the path ("/games/Zero Hour/" is "Zero Hour").
    std::string name(std::string_view path) const;
};
