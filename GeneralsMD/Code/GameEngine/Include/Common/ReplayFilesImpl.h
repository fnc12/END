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

#include "Common/ReplayFiles.h"

#include <string>
#include <string_view>
#include <vector>

// The replay folder on the disk: listed by the file system (as the Load Replay menu lists it), copied and deleted
// with the platform's file functions (as RecorderClass::archiveReplay and the menu's Save Replay copy).
class ReplayFilesImpl final : public ReplayFiles {
  public:
    // The folder ends in a path separator (RecorderClass::getReplayDir); the extension starts with a dot.
    ReplayFilesImpl(std::string replayDirectory, std::string replayExtension);

    std::vector<std::string> getReplayFileNames() const override;
    bool copyReplayFile(std::string_view sourceFileName, std::string_view targetFileName) override;
    bool deleteReplayFile(std::string_view fileName) override;

  private:
    std::string getPath(std::string_view fileName) const;

    std::string replayDirectory;
    std::string replayExtension;
};
