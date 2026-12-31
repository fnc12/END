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

#include "Common/SaveGameReplay.h"

#include "Common/Xfer.h"

#include <utility>

namespace {
    void xferStartTime(Xfer& xfer, SYSTEMTIME& startTime) {
        xfer.xferUnsignedShort(&startTime.wYear);
        xfer.xferUnsignedShort(&startTime.wMonth);
        xfer.xferUnsignedShort(&startTime.wDayOfWeek);
        xfer.xferUnsignedShort(&startTime.wDay);
        xfer.xferUnsignedShort(&startTime.wHour);
        xfer.xferUnsignedShort(&startTime.wMinute);
        xfer.xferUnsignedShort(&startTime.wSecond);
        xfer.xferUnsignedShort(&startTime.wMilliseconds);
    }

    void xferText(Xfer& xfer, std::string& text) {
        UnsignedInt size = static_cast<UnsignedInt>(text.size());
        xfer.xferUnsignedInt(&size);
        text.resize(size);
        if (size > 0) {
            xfer.xferUser(text.data(), static_cast<Int>(size));
        }
    }
}

void SaveGameReplay::crc(Xfer* xfer) {}

// Version 1: whether the save holds a replay; if it does, its bytes, its start time and its map path.
void SaveGameReplay::xfer(Xfer* xfer) {
    const XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);

    Bool hasMatchReplay = this->matchReplay.has_value();
    xfer->xferBool(&hasMatchReplay);
    if (!hasMatchReplay) {
        this->matchReplay.reset();
        return;
    }
    if (!this->matchReplay.has_value()) {
        this->matchReplay.emplace();
    }
    MatchReplay& replay = this->matchReplay.value();
    xferText(*xfer, replay.bytes);
    xferStartTime(*xfer, replay.startTime);
    xferText(*xfer, replay.mapPath);
}

void SaveGameReplay::loadPostProcess() {}

void SaveGameReplay::setMatchReplay(std::optional<MatchReplay> matchReplay) {
    this->matchReplay = std::move(matchReplay);
}

const std::optional<MatchReplay>& SaveGameReplay::getMatchReplay() const {
    return this->matchReplay;
}
