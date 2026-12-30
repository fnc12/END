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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/ReplayFilesImpl.h"

#include <utility>

ReplayFilesImpl::ReplayFilesImpl(std::string replayDirectory, std::string replayExtension) :
    replayDirectory(std::move(replayDirectory)), replayExtension(std::move(replayExtension)) {}

std::vector<std::string> ReplayFilesImpl::getReplayFileNames() const {
    return {};
}

bool ReplayFilesImpl::copyReplayFile(std::string_view, std::string_view) {
    return false;
}

bool ReplayFilesImpl::deleteReplayFile(std::string_view) {
    return false;
}

std::string ReplayFilesImpl::getPath(std::string_view fileName) const {
    return this->replayDirectory + std::string(fileName);
}
