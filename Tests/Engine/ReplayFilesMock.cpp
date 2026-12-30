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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "ReplayFilesMock.h"

std::vector<std::string> ReplayFilesMock::getReplayFileNames() const {
    this->calls.push_back(GetReplayFileNamesCall{});
    return this->replayFileNames;
}

bool ReplayFilesMock::copyReplayFile(std::string_view sourceFileName, std::string_view targetFileName) {
    this->calls.push_back(CopyReplayFileCall{std::string(sourceFileName), std::string(targetFileName)});
    const std::size_t copyIndex = this->copyReplayFileCount;
    ++this->copyReplayFileCount;
    if (copyIndex < this->copyReplayFileResults.size()) {
        return this->copyReplayFileResults.at(copyIndex);
    }
    return true;
}

bool ReplayFilesMock::deleteReplayFile(std::string_view fileName) {
    this->calls.push_back(DeleteReplayFileCall{std::string(fileName)});
    return this->deleteReplayFileResult;
}
