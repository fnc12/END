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

#include "Common/AutoReplayKeeper.h"

#include "Common/ReplayFiles.h"

#include <utility>

AutoReplayKeeper::AutoReplayKeeper(ReplayFiles& replayFiles, std::string replayExtension) :
    replayFiles(replayFiles), replayExtension(std::move(replayExtension)) {}

std::string AutoReplayKeeper::keepReplay(std::string_view, const SYSTEMTIME&, std::string_view) {
    return {};
}

void AutoReplayKeeper::deleteOldAutoReplays() {}

std::string AutoReplayKeeper::makeFileName(const SYSTEMTIME&, std::string_view, int) const {
    return {};
}

bool AutoReplayKeeper::isAutoReplayFileName(std::string_view) const {
    return false;
}

std::string AutoReplayKeeper::makeMapName(std::string_view) {
    return {};
}
