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

#include "GameClient/CinematicScene.h"

#include <variant>
#include <vector>

// CinematicScene for the tests: records every call in `calls` and answers with its public field. No game is touched.
class CinematicSceneMock final : public CinematicScene {
  public:
    struct IsPlayingCall {
        bool operator==(const IsPlayingCall&) const = default;
    };

    struct StopSpeechCall {
        bool operator==(const StopSpeechCall&) const = default;
    };

    using Call = std::variant<IsPlayingCall, StopSpeechCall>;

    // The calls in the order they were made; the const method (as the interface's) records too.
    mutable std::vector<Call> calls;

    // What isPlaying answers.
    bool playing = false;

    bool isPlaying() const override;
    void stopSpeech() override;
};
