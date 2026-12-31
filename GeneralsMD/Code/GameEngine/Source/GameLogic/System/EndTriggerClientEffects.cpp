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

// What the END triggers make one computer hear and see (see EndTriggerClientEffects.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggerClientEffects.h"

#include "Common/Xfer.h"
#include "GameLogic/EndTriggerClientServices.h"

#include "end_triggers/fixed_point.h"

#include <algorithm>
#include <format>

EndTriggerClientEffects::EndTriggerClientEffects(EndTriggerClientServices& endTriggerClientServices) :
    endTriggerClientServices(endTriggerClientServices) {}

void EndTriggerClientEffects::playSound(std::string_view soundName) {
    this->playCheckedSound(soundName, "everyone", std::nullopt, true);
}

void EndTriggerClientEffects::playSoundForPlayer(std::string_view soundName, std::int32_t playerIndex) {
    if (playerIndex < 0) {
        this->printTestLine("trigger_sound", std::format("sound={} for=no_player result=no_player", soundName));
        return;
    }
    this->playCheckedSound(soundName,
                           std::format("player{}", playerIndex),
                           std::nullopt,
                           playerIndex == this->endTriggerClientServices.localPlayerIndex());
}

void EndTriggerClientEffects::playSoundAt(std::string_view soundName, std::int32_t positionCell) {
    if (positionCell == etg::noPositionValue) {
        this->printTestLine("trigger_sound",
                            std::format("sound={} for=everyone at=no_position result=no_position", soundName));
        return;
    }
    this->playCheckedSound(soundName, "everyone", etg::Position::ofCell(positionCell), true);
}

void EndTriggerClientEffects::playCheckedSound(std::string_view soundName,
                                               std::string_view listenerText,
                                               const std::optional<etg::Position>& position,
                                               bool forThisComputer) {
    std::string fields = std::format("sound={} for={}", soundName, listenerText);
    if (position) {
        fields += std::format(" at={},{}", position->x, position->y);
    } else {
        fields += " at=nowhere";
    }
    if (!this->endTriggerClientServices.hasSound(soundName)) {
        this->printTestLine("trigger_sound", fields + " result=unknown_sound");
        return;
    }
    if (!forThisComputer) {
        this->printTestLine("trigger_sound", fields + " result=other_player");
        return;
    }
    std::optional<Coord3D> point;
    if (position) {
        Coord3D groundPoint;
        groundPoint.x = static_cast<Real>(position->x);
        groundPoint.y = static_cast<Real>(position->y);
        groundPoint.z = this->endTriggerClientServices.groundHeight(groundPoint.x, groundPoint.y);
        point = groundPoint;
    }
    this->endTriggerClientServices.playSound(soundName, point);
    this->printTestLine("trigger_sound", fields + " result=played");
}

void EndTriggerClientEffects::playMusic(std::string_view trackName) {
    if (!this->endTriggerClientServices.hasMusicTrack(trackName)) {
        this->printTestLine("trigger_music", std::format("track={} result=unknown_track", trackName));
        return;
    }
    this->overrideTrackName = trackName;
    this->endTriggerClientServices.stopMusic();
    this->endTriggerClientServices.playMusicTrack(trackName);
    this->printTestLine("trigger_music", std::format("track={} result=played", trackName));
}

void EndTriggerClientEffects::restoreMusic() {
    if (this->overrideTrackName.empty()) {
        this->printTestLine("trigger_music_restore", "result=no_override");
        return;
    }
    this->overrideTrackName.clear();
    this->endTriggerClientServices.stopMusic();
    const std::string backgroundTrackName = this->endTriggerClientServices.backgroundTrackName();
    if (backgroundTrackName.empty()) {
        this->printTestLine("trigger_music_restore", "background=none result=restored");
        return;
    }
    this->endTriggerClientServices.playMusicTrack(backgroundTrackName);
    this->printTestLine("trigger_music_restore", std::format("background={} result=restored", backgroundTrackName));
}

bool EndTriggerClientEffects::overridesBackgroundMusic() const {
    return !this->overrideTrackName.empty();
}

void EndTriggerClientEffects::moveCamera(std::int32_t playerIndex,
                                         std::int32_t positionCell,
                                         std::int32_t secondsCell,
                                         std::int32_t easeInCell,
                                         std::int32_t easeOutCell) {
    if (playerIndex < 0) {
        this->printTestLine("trigger_camera", "for=no_player result=no_player");
        return;
    }
    if (positionCell == etg::noPositionValue) {
        this->printTestLine("trigger_camera", std::format("for=player{} result=no_position", playerIndex));
        return;
    }
    const etg::Position position = etg::Position::ofCell(positionCell);
    const std::int32_t milliseconds = this->millisecondsOf(secondsCell);
    const std::int32_t easeInMilliseconds = std::min(this->millisecondsOf(easeInCell), milliseconds);
    const std::int32_t easeOutMilliseconds =
        std::min(this->millisecondsOf(easeOutCell), milliseconds - easeInMilliseconds);
    const std::string fields = std::format("for=player{} x={} y={} milliseconds={} ease_in={} ease_out={}",
                                           playerIndex,
                                           position.x,
                                           position.y,
                                           milliseconds,
                                           easeInMilliseconds,
                                           easeOutMilliseconds);
    if (playerIndex != this->endTriggerClientServices.localPlayerIndex()) {
        this->printTestLine("trigger_camera", fields + " result=other_player");
        return;
    }
    Coord3D destination;
    destination.x = static_cast<Real>(position.x);
    destination.y = static_cast<Real>(position.y);
    destination.z = this->endTriggerClientServices.groundHeight(destination.x, destination.y);
    this->endTriggerClientServices.moveCamera(destination,
                                              milliseconds,
                                              static_cast<Real>(easeInMilliseconds),
                                              static_cast<Real>(easeOutMilliseconds));
    this->printTestLine("trigger_camera", fields + " result=moved");
}

void EndTriggerClientEffects::selectObject(std::int32_t objectValue, std::int32_t playerIndex) {
    if (objectValue == 0) {
        this->printTestLine("trigger_select", "object=none result=no_object");
        return;
    }
    if (playerIndex < 0) {
        this->printTestLine("trigger_select", std::format("object={} for=no_player result=no_player", objectValue));
        return;
    }
    const std::string fields = std::format("object={} for=player{}", objectValue, playerIndex);
    if (playerIndex != this->endTriggerClientServices.localPlayerIndex()) {
        this->printTestLine("trigger_select", fields + " result=other_player");
        return;
    }
    if (!this->endTriggerClientServices.selectObject(objectValue)) {
        this->printTestLine("trigger_select", fields + " result=not_selectable");
        return;
    }
    this->printTestLine("trigger_select", fields + " result=selected");
}

void EndTriggerClientEffects::reset() {
    this->overrideTrackName.clear();
}

void EndTriggerClientEffects::crc(Xfer*) {}

void EndTriggerClientEffects::xfer(Xfer* xfer) {
    if (xfer == nullptr) {
        return;
    }
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);
    AsciiString trackName(this->overrideTrackName.c_str());
    xfer->xferAsciiString(&trackName);
    this->overrideTrackName = trackName.str();
}

void EndTriggerClientEffects::loadPostProcess() {
    if (this->overrideTrackName.empty()) {
        return;
    }
    this->endTriggerClientServices.stopMusic();
    this->endTriggerClientServices.playMusicTrack(this->overrideTrackName);
}

std::int32_t EndTriggerClientEffects::millisecondsOf(std::int32_t secondsCell) const {
    if (secondsCell <= 0) {
        return 0;
    }
    return static_cast<std::int32_t>(std::int64_t{secondsCell} * 1000 / etg::fixedOne);
}

void EndTriggerClientEffects::printTestLine(std::string_view kind, std::string_view fields) {
    this->endTriggerClientServices.printTestLine(
        std::format("TEST_MAP {} frame={} {}\n", kind, this->endTriggerClientServices.logicFrame(), fields));
}
