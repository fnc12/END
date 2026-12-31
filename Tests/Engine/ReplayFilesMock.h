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

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// ReplayFiles for the tests: records every call in `calls` (the arguments copied) and answers with the values of its
// public fields. Nothing is read from or written to the disk.
class ReplayFilesMock final : public ReplayFiles {
  public:
    struct GetReplayFileNamesCall {
        bool operator==(const GetReplayFileNamesCall&) const = default;
    };

    struct CopyReplayFileCall {
        std::string sourceFileName;
        std::string targetFileName;

        bool operator==(const CopyReplayFileCall&) const = default;
    };

    struct DeleteReplayFileCall {
        std::string fileName;

        bool operator==(const DeleteReplayFileCall&) const = default;
    };

    using Call = std::variant<GetReplayFileNamesCall, CopyReplayFileCall, DeleteReplayFileCall>;

    // The calls in the order they were made; getReplayFileNames is const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    // What the methods answer. copyReplayFile answers the results of copyReplayFileResults in turn, true once they
    // are used up.
    std::vector<std::string> replayFileNames;
    std::vector<bool> copyReplayFileResults;
    bool deleteReplayFileResult = true;

    std::vector<std::string> getReplayFileNames() const override;
    bool copyReplayFile(std::string_view sourceFileName, std::string_view targetFileName) override;
    bool deleteReplayFile(std::string_view fileName) override;

  private:
    std::size_t copyReplayFileCount = 0;
};
