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

#include <set>
#include <string>
#include <variant>
#include <vector>

// EndTriggerClientServices for the tests: records every call in `calls` (the arguments copied) and answers with its
// public fields. Nothing of the engine is touched.
class EndTriggerClientServicesMock final : public EndTriggerClientServices {
  public:
    struct LogicFrameCall {
        bool operator==(const LogicFrameCall&) const = default;
    };

    struct LocalPlayerIndexCall {
        bool operator==(const LocalPlayerIndexCall&) const = default;
    };

    struct HasSoundCall {
        std::string soundName;

        bool operator==(const HasSoundCall&) const = default;
    };

    struct HasMusicTrackCall {
        std::string trackName;

        bool operator==(const HasMusicTrackCall&) const = default;
    };

    // A point of none (not in the world) is positional == false with x, y and z 0.
    struct PlaySoundCall {
        std::string soundName;
        bool positional = false;
        Real x = 0.0f;
        Real y = 0.0f;
        Real z = 0.0f;

        bool operator==(const PlaySoundCall&) const = default;
    };

    struct StopMusicCall {
        bool operator==(const StopMusicCall&) const = default;
    };

    struct PlayMusicTrackCall {
        std::string trackName;

        bool operator==(const PlayMusicTrackCall&) const = default;
    };

    struct BackgroundTrackNameCall {
        bool operator==(const BackgroundTrackNameCall&) const = default;
    };

    struct GroundHeightCall {
        Real x = 0.0f;
        Real y = 0.0f;

        bool operator==(const GroundHeightCall&) const = default;
    };

    struct MoveCameraCall {
        Real x = 0.0f;
        Real y = 0.0f;
        Real z = 0.0f;
        Int milliseconds = 0;
        Real easeInMilliseconds = 0.0f;
        Real easeOutMilliseconds = 0.0f;

        bool operator==(const MoveCameraCall&) const = default;
    };

    struct SelectObjectCall {
        std::int32_t objectValue = 0;

        bool operator==(const SelectObjectCall&) const = default;
    };

    struct PrintTestLineCall {
        std::string line;

        bool operator==(const PrintTestLineCall&) const = default;
    };

    using Call = std::variant<LogicFrameCall,
                              LocalPlayerIndexCall,
                              HasSoundCall,
                              HasMusicTrackCall,
                              PlaySoundCall,
                              StopMusicCall,
                              PlayMusicTrackCall,
                              BackgroundTrackNameCall,
                              GroundHeightCall,
                              MoveCameraCall,
                              SelectObjectCall,
                              PrintTestLineCall>;

    // The calls in the order they were made; the const methods (as the interface's) record too.
    mutable std::vector<Call> calls;

    // What the methods answer: logicFrame the frame, localPlayerIndex the local player, hasSound whether the name is in
    // sounds, hasMusicTrack whether it is in musicTracks, backgroundTrackName the background track, groundHeight the
    // ground height everywhere, selectObject whether the object can be selected.
    UnsignedInt frame = 0;
    std::int32_t localPlayer = -1;
    std::set<std::string> sounds;
    std::set<std::string> musicTracks;
    std::string backgroundTrack;
    Real ground = 0.0f;
    bool selectable = true;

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
};
