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

#include <cstddef>
#include <string>
#include <string_view>

class ReplayFiles;

// Keeps the replays of the last matches. EA keeps one replay of the last match ("Last Replay", 00000000.rep), and
// every new match overwrites it. When a match's replay is finished, a copy of it is kept as an auto replay named
// after the match's start and map, "Auto 2026-12-30 14-05-33 Tournament Desert.rep" (the date sorts by name, so the
// Load Replay list shows them in the order they were played), and of the auto replays only the newest
// keptReplayCount stay. Only names of that form are ever deleted: a replay the player saved by a name is never touched.
class AutoReplayKeeper {
  public:
    static constexpr std::size_t keptReplayCount = 10;

    // The extension of the replay files, starting with a dot (RecorderClass::getReplayExtention).
    AutoReplayKeeper(ReplayFiles& replayFiles, std::string replayExtension);

    // Copies the finished replay (a file name in the replay folder) to an auto replay of the match that started at
    // startTime on the map at mapPath, then deletes the auto replays older than the newest keptReplayCount. When a
    // file of the name is there already (two matches started in the same second), the copy gets a number: "... (2)".
    // Returns the auto replay's file name; empty when it could not be copied (then nothing is deleted).
    std::string keepReplay(std::string_view replayFileName, const SYSTEMTIME& startTime, std::string_view mapPath);

    // Deletes the oldest auto replays until keptReplayCount are left; other replays are not touched.
    void deleteOldAutoReplays();

    // The auto replay's file name: "Auto <yyyy-mm-dd hh-mm-ss>[ <map>][ (<number>)]<extension>", the number only
    // from 2 on.
    std::string makeFileName(const SYSTEMTIME& startTime, std::string_view mapPath, int number) const;

    // Whether the file name has the form makeFileName makes (the extension in any case).
    bool isAutoReplayFileName(std::string_view fileName) const;

    // The map's name for a file name: the map file's name without its folder and extension, with the characters a file
    // name cannot hold on Windows replaced by '_', at most maximumMapNameLength characters; empty for an empty path.
    static std::string makeMapName(std::string_view mapPath);

    static constexpr std::size_t maximumMapNameLength = 48;

  private:
    ReplayFiles& replayFiles;
    std::string replayExtension;
};
