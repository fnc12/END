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

// GeneralsX @bugfix fnc12 11/12/2026 The countdown of the resolution dialog (GameClient/ResolutionConfirmation.h).

#include "GameClient/ResolutionConfirmation.h"

ResolutionConfirmation::ResolutionConfirmation(std::chrono::steady_clock::duration timeout) : timeout(timeout) {}

void ResolutionConfirmation::start(std::chrono::steady_clock::time_point now) {
    this->startTime = now;
    this->started = true;
}

void ResolutionConfirmation::stop() {
    this->started = false;
}

bool ResolutionConfirmation::running() const {
    return this->started;
}

int ResolutionConfirmation::secondsLeft(std::chrono::steady_clock::time_point now) const {
    if (!this->started) {
        return 0;
    }
    const std::chrono::steady_clock::duration left = this->timeout - (now - this->startTime);
    if (left <= std::chrono::steady_clock::duration::zero()) {
        return 0;
    }
    return static_cast<int>(std::chrono::ceil<std::chrono::seconds>(left).count());
}

bool ResolutionConfirmation::expired(std::chrono::steady_clock::time_point now) const {
    return this->started && now - this->startTime >= this->timeout;
}
