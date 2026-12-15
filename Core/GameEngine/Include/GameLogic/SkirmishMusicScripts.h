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

#pragma once

#include "Lib/BaseType.h"

#include <vector>

class Script;
class ScriptList;
class SidesList;

// GeneralsX @bugfix fnc12 15/12/2026 The skirmish music plays the whole match, with short pauses between tracks.
// EA's SkirmishScripts.scb plays each faction's tracks one after another on timers set when a track starts (200 to
// 230 s, longer than most tracks), with Game_Silent filling the rest after a track has finished: 20 to 40 s of silence
// between tracks. After the last track it should start again from the first, but the restart waits for the track
// counter to equal 10 while the last track leaves it at 12 (USA, GLA; China 9 against 11), so the music stops for good
// after 35 to 40 minutes. Applied to the skirmish scripts of every skirmish and multiplayer map once they are loaded
// (the stock ones or a map's own), by their shape, not their names:
//  - a script that changes the music when a track has completed (MUSIC_TRACK_HAS_COMPLETED + MUSIC_SET_TRACK) starts
//    the next track after a short pause: the timer the completed track's script set is set again to the pause, or its
//    own timers (the restart after the last track) are set to the pause;
//  - a restart condition (TIMER_EXPIRED of a timer + COUNTER equal to a value) waits for the counter value the script
//    that sets that timer requires.
// Only music timers and counters change; the script engine is not part of the logic CRC.
class SkirmishMusicScripts {
  public:
    static constexpr Real PAUSE_SECONDS = 3.0f;

    // Fixes the scripts of every skirmish side; returns the number of changes made.
    Int fix(SidesList& sidesList);

  private:
    void collect(ScriptList& scriptList);
    Int shortenPauses();
    Int fixRestartCounters();

    std::vector<Script*> scripts;
};
