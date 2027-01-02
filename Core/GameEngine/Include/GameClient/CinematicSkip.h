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

// Esc skips the cinematic of a campaign mission (the owner, 01.01.2027: "в кампании тоже esc должен работать в END";
// a player asked how to skip the story). EA let Esc skip only the movies (the intro, the mission's briefing movie on its
// load screen); in a scripted cinematic, with the player's input off, Esc opened the pause menu.
// The skip runs the game fast until the script gives the input back: every logic frame of the cinematic still runs, in
// order (the scripts, the units, the camera's moves), as EA's own fast run of the script debugger does
// (ScriptEngine::isTimeFast: no frame limit, 1 frame in 10 drawn). So the mission goes on from where the cinematic ends,
// as if it were watched. Its speech is stopped frame by frame, so no dialogue line carries on after it.
// Only in a single player game (CinematicScene::isPlaying): a replay and a network game never skip, so the logic CRCs
// of replays stay as they are. Client only: nothing reaches the network or the recorder.
// Standalone (no engine types): Tests/Catch2/cinematic_skip_tests.cpp.

#pragma once

class CinematicScene;

class CinematicSkip {
  public:
    explicit CinematicSkip(CinematicScene& cinematicScene);

    // Esc: starts skipping the cinematic that plays. False (and nothing) when none plays or it is skipped already:
    // then Esc does what it did (the pause menu).
    bool skip();

    // Every client frame: while skipping, the speech is stopped; the skip ends with the cinematic (the speech of that
    // frame plays: the mission's first words with the input back).
    void update();

    // The cinematic is being skipped: the game runs fast.
    bool isSkipping() const;

  private:
    CinematicScene& cinematicScene;
    bool skipping = false;
};
