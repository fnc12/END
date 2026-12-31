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

#include "GameLogic/EndTriggerClientServices.h"

class AudioEventRTS;

// EndTriggerClientServices of the game: ThePlayerList, TheAudio, TheScriptEngine, TheTerrainLogic, TheTacticalView,
// TheGameLogic, TheInGameUI and TheMessageStream, each asked only when it exists.
class EndTriggerClientServicesImpl final : public EndTriggerClientServices {
  public:
    UnsignedInt logicFrame() const override;

    std::int32_t localPlayerIndex() const override;

    bool hasSound(std::string_view soundName) const override;

    bool hasMusicTrack(std::string_view trackName) const override;

    void playSound(std::string_view soundName, const std::optional<Coord3D>& point) override;

    void stopMusic() override;

    void playMusicTrack(std::string_view trackName) override;

    std::string backgroundTrackName() const override;

    Real groundHeight(Real x, Real y) const override;

    void moveCamera(const Coord3D& destination,
                    Int milliseconds,
                    Real easeInMilliseconds,
                    Real easeOutMilliseconds) override;

    bool selectObject(std::int32_t objectValue) override;

    void printTestLine(std::string_view line) override;

  private:
    // The audio event for this computer's player, given to the audio manager (when there is one).
    void addForLocalPlayer(AudioEventRTS& audioEvent) const;
};
