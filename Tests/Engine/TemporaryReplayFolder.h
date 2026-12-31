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

#include <filesystem>
#include <string>
#include <string_view>

// A replay folder for one test in the system's temporary folder, empty at the start, deleted when the test is done.
class TemporaryReplayFolder {
  public:
    TemporaryReplayFolder();
    ~TemporaryReplayFolder();

    TemporaryReplayFolder(const TemporaryReplayFolder&) = delete;
    TemporaryReplayFolder& operator=(const TemporaryReplayFolder&) = delete;

    // The folder as RecorderClass::getReplayDir gives it: ending in a path separator.
    std::string getDirectory() const;

    void write(std::string_view fileName, std::string_view contents) const;
    std::string read(std::string_view fileName) const;
    bool exists(std::string_view fileName) const;

    // Makes a folder of that name in the replay folder.
    void createFolder(std::string_view folderName) const;

    // Deletes the replay folder (the destructor does it as well).
    void remove() const;

  private:
    std::filesystem::path folderPath;
};
