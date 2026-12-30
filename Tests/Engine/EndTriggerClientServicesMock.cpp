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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "EndTriggerClientServicesMock.h"

UnsignedInt EndTriggerClientServicesMock::logicFrame() const {
    this->calls.push_back(LogicFrameCall{});
    return this->frame;
}

std::int32_t EndTriggerClientServicesMock::localPlayerIndex() const {
    this->calls.push_back(LocalPlayerIndexCall{});
    return this->localPlayer;
}

bool EndTriggerClientServicesMock::hasSound(std::string_view soundName) const {
    this->calls.push_back(HasSoundCall{std::string(soundName)});
    return this->sounds.contains(std::string(soundName));
}

bool EndTriggerClientServicesMock::hasMusicTrack(std::string_view trackName) const {
    this->calls.push_back(HasMusicTrackCall{std::string(trackName)});
    return this->musicTracks.contains(std::string(trackName));
}

void EndTriggerClientServicesMock::playSound(std::string_view soundName, const std::optional<Coord3D>& point) {
    if (point) {
        this->calls.push_back(PlaySoundCall{std::string(soundName), true, point->x, point->y, point->z});
    } else {
        this->calls.push_back(PlaySoundCall{std::string(soundName)});
    }
}

void EndTriggerClientServicesMock::stopMusic() {
    this->calls.push_back(StopMusicCall{});
}

void EndTriggerClientServicesMock::playMusicTrack(std::string_view trackName) {
    this->calls.push_back(PlayMusicTrackCall{std::string(trackName)});
}

std::string EndTriggerClientServicesMock::backgroundTrackName() const {
    this->calls.push_back(BackgroundTrackNameCall{});
    return this->backgroundTrack;
}

Real EndTriggerClientServicesMock::groundHeight(Real x, Real y) const {
    this->calls.push_back(GroundHeightCall{x, y});
    return this->ground;
}

void EndTriggerClientServicesMock::moveCamera(const Coord3D& destination,
                                              Int milliseconds,
                                              Real easeInMilliseconds,
                                              Real easeOutMilliseconds) {
    this->calls.push_back(MoveCameraCall{destination.x,
                                         destination.y,
                                         destination.z,
                                         milliseconds,
                                         easeInMilliseconds,
                                         easeOutMilliseconds});
}

bool EndTriggerClientServicesMock::selectObject(std::int32_t objectValue) {
    this->calls.push_back(SelectObjectCall{objectValue});
    return this->selectable;
}

void EndTriggerClientServicesMock::printTestLine(std::string_view line) {
    this->calls.push_back(PrintTestLineCall{std::string(line)});
}
