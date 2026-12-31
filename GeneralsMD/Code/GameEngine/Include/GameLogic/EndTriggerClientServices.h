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

#include "Lib/BaseType.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// What the END triggers' sounds, music, camera and selection need of the game on this computer
// (EndTriggerClientEffects): the local player, the audio manager, the script engine's music, the terrain, the tactical
// view and the selection of the interface (EndTriggerClientServicesImpl), so they are tested without any of them (EndTriggerClientServicesMock). None of it is
// game logic: what one computer hears and sees.
class EndTriggerClientServices {
  public:
    virtual ~EndTriggerClientServices() = default;

    // The logic frame now (the frame of the test lines).
    virtual UnsignedInt logicFrame() const = 0;

    // The player index of this computer's player (PlayerList::getLocalPlayer), -1 when there is none.
    virtual std::int32_t localPlayerIndex() const = 0;

    // Whether the audio manager knows a sound of that name, an effect or speech (the game's INI files or the map's own
    // audio, MapAudioEvents); a music track is no sound.
    virtual bool hasSound(std::string_view soundName) const = 0;

    // Whether the audio manager knows a music track of that name (Music.ini or the map's own audio).
    virtual bool hasMusicTrack(std::string_view trackName) const = 0;

    // Starts the sound for this computer's player: from the point in the world, or not in the world (none). Not
    // logical audio: its random choices are this computer's own, never the game logic's.
    virtual void playSound(std::string_view soundName, const std::optional<Coord3D>& point) = 0;

    // Stops the music that plays now, fading out (AHSV_StopTheMusicFade, as EA's MUSIC_SET_TRACK with a fade-out).
    virtual void stopMusic() = 0;

    // Starts the music track for this computer's player.
    virtual void playMusicTrack(std::string_view trackName) = 0;

    // The track EA's scripts set last (ScriptEngine::getCurrentTrackName), "" when none.
    virtual std::string backgroundTrackName() const = 0;

    // The height of the ground at the point (TerrainLogic::getGroundHeight).
    virtual Real groundHeight(Real x, Real y) const = 0;

    // Moves this computer's camera to the point (View::moveCameraTo, as EA's MOVE_CAMERA_TO), the times in
    // milliseconds of real time.
    virtual void
    moveCamera(const Coord3D& destination, Int milliseconds, Real easeInMilliseconds, Real easeOutMilliseconds) = 0;

    // Selects the object (its ObjectID) for this computer's player alone, as his click on it does: the interface's
    // selection (InGameUI) and his selection message (MSG_CREATE_SELECTED_GROUP_NO_SOUND), so his orders go to it.
    // False, and nothing changed, when there is no such object or it cannot be selected.
    virtual bool selectObject(std::int32_t objectValue) = 0;

    // A line of a test game's output (TEST_MAP ...): on stderr in a -testMap game, nothing in another game.
    virtual void printTestLine(std::string_view line) = 0;
};
