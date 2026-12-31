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

#include "Common/MatchReplay.h"
#include "Common/Snapshot.h"

#include <optional>

class Xfer;

// The save game block of the match's replay (CHUNK_MatchReplay): the replay the match had when it was saved. A save
// of a game that is not recorded (a replay played back, a campaign mission) and a save of an older build hold none;
// such a load is recorded as a replay that starts from the save (Common/ReplayStart.h). An older build skips the block
// as an unknown one.
class SaveGameReplay : public Snapshot {
  public:
    void crc(Xfer* xfer) override;
    void xfer(Xfer* xfer) override;
    void loadPostProcess() override;

    // What the next save holds (GameState::saveGame) and what the last load read (GameState::loadGame).
    void setMatchReplay(std::optional<MatchReplay> matchReplay);
    const std::optional<MatchReplay>& getMatchReplay() const;

  private:
    std::optional<MatchReplay> matchReplay;
};
