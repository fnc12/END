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

#pragma once

#include "Common/AsciiString.h"

// -testMapSaveFrame (Common/TestMap.h): saves the game, loads the save at once and
// prints "TEST_MAP save_load ..." with the logic CRC before and after. The line also gives the END version the save
// names (end_version=, empty for a save of a build before END 0.1.0); with -testMapLoadFile that save is loaded and
// nothing is saved.
class TestMapSaveLoadCheck {
  public:
    // The settings' -testMapLoadFile (empty: save the game first).
    explicit TestMapSaveLoadCheck(const AsciiString& loadFile);

    // FALSE when the save or the load failed.
    Bool saveAndLoad() const;

  private:
    AsciiString loadFile;
};
