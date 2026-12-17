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

// GeneralsX @feature fnc12 10/12/2026 Whether a folder is Zero Hour's data, and which Zero Hour folder a folder the
// player picked means. The game cannot start without its archives: INIZH.big, W3DZH.big, TexturesZH.big,
// TerrainZH.big, WindowZH.big and MapsZH.big (the language's archives differ per language, so they are not asked
// for). A player may pick the game's folder, the folder it is in (Steam's "common", a Steam library, Steam itself:
// "Command & Conquer Generals - Zero Hour" inside), or a folder inside it (Data). Standalone:
// Tests/Catch2/game_data_startup_tests.cpp.

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Common/GameDataFolderChoice.h"
#include "Common/GameDataSystem.h"

class GameDataFolderCheck {
  public:
    explicit GameDataFolderCheck(const GameDataSystem& gameDataSystem);

    // The game's archives the folder lacks, in the order above; none when it is Zero Hour's data.
    std::vector<std::string> missingFiles(std::string_view folder) const;

    // The Zero Hour folder the picked folder means: the first of the picked folder, the folders inside it, Steam's
    // install folder under it (as a Steam library or Steam itself) and the folder it is in that has all the
    // archives. None has them: the first one that has INIZH.big at least, else the picked folder, with what it lacks.
    GameDataFolderChoice resolve(std::string_view pickedFolder) const;

  private:
    bool hasFile(std::string_view folder, std::string_view name) const;

    const GameDataSystem& gameDataSystem;
};
