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

#pragma once

#include <string>
#include <string_view>
#include <vector>

// The files of the replay folder (RecorderClass::getReplayDir), named without the folder: what AutoReplayKeeper
// reads and changes there, so a test gives it a folder of its own.
class ReplayFiles {
  public:
    virtual ~ReplayFiles() = default;

    // The names of the replay files in the folder (with the replay extension, without the folder).
    virtual std::vector<std::string> getReplayFileNames() const = 0;

    // Copies a replay file of the folder to a new name in the folder; false when the copy fails, also when a file of
    // the new name is there already (it is never overwritten).
    virtual bool copyReplayFile(std::string_view sourceFileName, std::string_view targetFileName) = 0;

    // Deletes a replay file of the folder; false when it is not deleted.
    virtual bool deleteReplayFile(std::string_view fileName) = 0;
};
