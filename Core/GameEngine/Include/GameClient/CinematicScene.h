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

// The game as the skip of a campaign cinematic sees it (GameClient/CinematicSkip.h). The engine's one:
// GameClient/CinematicSceneImpl.h; the tests': Tests/Catch2/CinematicSceneMock.h.

#pragma once

class CinematicScene {
  public:
    virtual ~CinematicScene() = default;

    // A cinematic plays: a script has turned the player's input off (ScriptActions' DISABLE_INPUT, the letterboxed
    // scenes of the campaign missions) in a single player game (a campaign mission, a Generals' Challenge), not in a
    // replay, not over the network and not while the game is paused.
    virtual bool isPlaying() const = 0;

    // Stops the speech that plays (the cinematic's dialogue), so no line goes on after the skipped cinematic.
    virtual void stopSpeech() = 0;
};
