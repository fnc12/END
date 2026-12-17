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

// GeneralsX @bugfix fnc12 11/12/2026 The countdown of the "keep this resolution?" dialog after a resolution change in
// OPTIONS. EA wrote it (ResolutionDialogUpdate in MainMenu.cpp: 15 s, then back to the old mode) and commented it out
// before release, so the dialog waited forever: a player whose monitor went black after the change could not see it,
// let alone press Cancel. Now the old mode comes back by itself when the time is up.
//
// Standalone (no engine types): unit tested in Tests/Catch2/resolution_confirmation_tests.cpp.

#pragma once

#include <chrono>

class ResolutionConfirmation {
  public:
    explicit ResolutionConfirmation(std::chrono::steady_clock::duration timeout);

    void start(std::chrono::steady_clock::time_point now);

    void stop();

    bool running() const;

    // Whole seconds left, rounded up: the full timeout at the start, 1 in the last second, 0 once the time is up.
    int secondsLeft(std::chrono::steady_clock::time_point now) const;

    bool expired(std::chrono::steady_clock::time_point now) const;

  private:
    std::chrono::steady_clock::duration timeout;

    std::chrono::steady_clock::time_point startTime;

    bool started = false;
};
