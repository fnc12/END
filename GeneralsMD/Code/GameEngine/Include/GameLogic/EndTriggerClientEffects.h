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

#include "Common/Snapshot.h"
#include "Common/Xfer.h"

#include "end_triggers/position.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

class EndTriggerClientServices;

// What the END triggers make one computer hear and see (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 4): the sounds of
// sound.play, sound.play_for and sound.play_at, the track of music.play that plays instead of the background music
// until music.restore, camera.move_to's move of a player's camera and object.select's selection of an object for its
// player. The triggers run the same on every computer; each computer plays a sound, moves its camera or selects only
// when it is for its own player, through EndTriggerClientServices. Nothing here is game logic: no logic reads it, it
// adds nothing to the logic CRC, and the sounds are not logical audio (their random choices are each computer's own),
// so replays stay as they are. A selection reaches the game logic only as the player's own click does: his selection
// message, sent by his computer and kept in the replay.
//
// The arguments are the trigger values as they come: a player is its player index (-1: none), a position its cell
// (etg::Position, etg::noPositionValue: none), seconds a fixed cell (1/65536 s), an object its ObjectID (0: none). In a
// -testMap game each call prints a TEST_MAP trigger_sound, trigger_music, trigger_music_restore, trigger_camera or
// trigger_select line with what it did.
//
// The track of music.play is saved with the game (its own block of the save, CHUNK_EndTriggerMusic): after a load it
// plays again instead of the background music.
class EndTriggerClientEffects : public Snapshot {
  public:
    explicit EndTriggerClientEffects(EndTriggerClientServices& endTriggerClientServices);

    // sound.play: every player hears the sound, not in the world.
    void playSound(std::string_view soundName);

    // sound.play_for: only the player's computer plays the sound, not in the world; nothing for no player.
    void playSoundForPlayer(std::string_view soundName, std::int32_t playerIndex);

    // sound.play_at: every player hears the sound from the point on the ground; nothing for no position.
    void playSoundAt(std::string_view soundName, std::int32_t positionCell);

    // music.play: the background music stops and the track plays instead, until restoreMusic; a name the audio manager
    // does not know as a music track does nothing.
    void playMusic(std::string_view trackName);

    // music.restore: the track of playMusic stops and the background music plays again (the track EA's scripts set
    // last, when there is one); nothing when no track of playMusic plays.
    void restoreMusic();

    // Whether a track of playMusic plays instead of the background music: ScriptActions::doMusicTrackChange then only
    // remembers EA's new track (restoreMusic plays it), ScriptEngine::loadPostProcess does not start it.
    bool overridesBackgroundMusic() const;

    // camera.move_to: the player's computer moves its camera to the point on the ground in that many seconds, easing in
    // and out (the ease times held within 0 and the move, ease out cut so both fit); 0 seconds or less moves it at
    // once. Nothing for no player or no position.
    void moveCamera(std::int32_t playerIndex,
                    std::int32_t positionCell,
                    std::int32_t secondsCell,
                    std::int32_t easeInCell,
                    std::int32_t easeOutCell);

    // object.select: the player's computer selects the object alone (what it had selected is deselected), as EA's
    // OBJECT_FORCE_SELECT and as the player's click on it. Nothing for no object, no player or an object that cannot
    // be selected.
    void selectObject(std::int32_t objectValue, std::int32_t playerIndex);

    // A new map: no track of playMusic plays.
    void reset();

    // Nothing: none of it is game logic.
    void crc(Xfer* xfer) override;

    // The track of playMusic ("" when none).
    void xfer(Xfer* xfer) override;

    // A loaded game whose track of playMusic was playing plays it again.
    void loadPostProcess() override;

  private:
    // The milliseconds of a fixed cell of seconds, cut toward zero; 0 for less than 0.
    std::int32_t millisecondsOf(std::int32_t secondsCell) const;

    // The sound once its player and its position are checked: a sound the audio manager knows plays on this computer
    // when it is for this computer's player (from the position on the ground, when there is one); the test line in any
    // case, listenerText naming who hears it.
    void playCheckedSound(std::string_view soundName,
                          std::string_view listenerText,
                          const std::optional<etg::Position>& position,
                          bool forThisComputer);

    // A TEST_MAP line with the logic frame after its kind: "TEST_MAP <kind> frame=<frame> <fields>".
    void printTestLine(std::string_view kind, std::string_view fields);

    static constexpr XferVersion currentVersion = 1;

    EndTriggerClientServices& endTriggerClientServices;

    std::string overrideTrackName;
};
