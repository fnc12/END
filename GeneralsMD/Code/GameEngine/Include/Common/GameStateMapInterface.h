/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 END contributors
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

#pragma once

#include "Common/Snapshot.h"

// END @refactor fnc12 17/12/2026 What GameState needs of the save file's map chunk: the chunk itself (a snapshot) and
// clearing the scratch pad maps that loaded saves extracted. GameStateMap is the game's one (owned by GameEngine); the
// engine unit tests (Tests/Engine) give GameState a fake, since GameStateMap's destructor deletes the .map files of
// the save folder.
class GameStateMapInterface : public Snapshot {
  public:
    virtual ~GameStateMapInterface() = default;

    // Deletes the scratch pad maps from the save folder.
    virtual void clearScratchPadMaps() = 0;
};
