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

#include <optional>
#include <span>
#include <string>
#include <vector>

class LobbySlotRules;
class LobbySlots;

// What the start of a game (GameLogic::startNewGame) does by the map's slot rules (LobbySlotRules), for skirmish, LAN
// and replay alike: it refuses a setup that breaks them (another player's lobby could have been changed), picks a
// random faction among the slot's, gives the faction's starting buildings and units only to a slot that has a start
// position and whose rules give them, and starts the camera of a player without a start position at an ally's. A map
// without rules starts as always.
class GameStartSlotRules {
  public:
    explicit GameStartSlotRules(const LobbySlotRules& lobbySlotRules);

    // The first rule the slots break (LobbySlotRules::findSetupProblem), or a slot whose random faction has none of
    // randomPlayerTemplates (the game's factions a random pick takes) to pick from; nothing when the game may start
    // and for a map without rules.
    std::optional<std::string> findStartProblem(const LobbySlots& lobbySlots,
                                                std::span<const Int> randomPlayerTemplates) const;

    // The factions of randomPlayerTemplates the slot offers, in their order: all of them for a map without rules.
    std::vector<Int> findRandomPlayerTemplates(Int slotIndex, std::span<const Int> randomPlayerTemplates) const;

    // The slot's player gets its faction's starting buildings and units at its start position (from 0, -1 for none).
    Bool placesStartingObjects(Int slotIndex, Int startPosition) const;

    // The slot's computer gets the skirmish AI (AISkirmishPlayer, which builds and attacks by the skirmish scripts):
    // every slot but one the map's triggers drive (LobbySlotRules::isMapControlled), whose computer is a plain
    // AIPlayer that builds and moves nothing by itself. Every slot of a map without rules.
    bool drivesWithSkirmishAI(Int slotIndex) const;

    // The start position (from 0) the local player's camera starts at: its own, or for a slot that takes no start
    // position the first ally's (the lowest slot of its team that has one); -1 when there is none.
    Int findCameraStartPosition(Int localSlotIndex, const LobbySlots& lobbySlots) const;

  private:
    // A human or a computer plays the slot.
    Bool isPlayed(const LobbySlots& lobbySlots, Int slotIndex) const;

    const LobbySlotRules& lobbySlotRules;
};
