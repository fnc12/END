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

#include "GameNetwork/GameInfo.h"
#include "end_map/map_slot_row.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>

class LobbySlots;
class PlayerTemplateIndexes;

// What a lobby (skirmish, LAN) offers for a map with slot rules (MapMetaData::mapSlots, end_map::MapSlotRow): the
// map's slots in position order are the lobby's slots, the slots after them are closed. Each slot's row says who may
// take it (a human, a computer, the map's computer, anyone), which factions, teams and start positions it offers, and
// whether the lobby may change its controller and difficulty. A map without rows has no rules: everything is allowed
// and nothing changes, as the lobbies always were.
//
// Slot 0 is the local player of a skirmish and the host of a LAN game; a map whose slot 0 no human may take, and a
// dedicated host (who watches from slot 0), cannot host the rules (findHostingProblem). With rules, no slot offers an
// observer: the map says who plays.
class LobbySlotRules {
  public:
    LobbySlotRules(std::span<const end_map::MapSlotRow> mapSlots, const PlayerTemplateIndexes& playerTemplateIndexes);

    Bool hasRules() const;

    // Why the lobby cannot seat its players by the rules; nothing when it can, and for a map without rules.
    std::optional<std::string> findHostingProblem(Bool dedicatedHost) const;

    // The slots for a newly chosen map: a computer slot takes a computer of its difficulty, a human slot is opened
    // for a human, a slot after the map's is closed; then keepSlotsWithinRules. Humans already seated stay.
    void setUpSlots(LobbySlots& lobbySlots) const;

    // Brings every slot back within its rules, changing only what breaks one: a state the slot does not offer, a
    // faction, team or start position it does not offer (the faction becomes random, the team the slot's first, the
    // start position random), a hidden faction (the slot's first). A human in a slot no human may take stays, for
    // findSetupProblem to name.
    void keepSlotsWithinRules(LobbySlots& lobbySlots) const;

    // The lobby offers this state for the slot.
    Bool allowsState(Int slotIndex, SlotState slotState) const;

    // The lobby offers no other state for the slot than the one it has: its player list is disabled.
    Bool isControllerLocked(Int slotIndex) const;

    // The slot's computer is driven by the map's triggers (end_map::SlotRuleValues::mapController).
    Bool isMapControlled(Int slotIndex) const;

    // The map sets the slot's faction and the lobby does not show it.
    Bool isFactionHidden(Int slotIndex) const;

    Bool allowsPlayerTemplate(Int slotIndex, Int playerTemplate) const;

    // teamNumber from 0, -1 for no team.
    Bool allowsTeam(Int slotIndex, Int teamNumber) const;

    // startPosition from 0, -1 for random.
    Bool allowsStartPosition(Int slotIndex, Int startPosition) const;

    // The slot's player takes one of the map's start positions (not a slot that starts at none).
    Bool takesStartPosition(Int slotIndex) const;

    // The slot's player gets its faction's starting buildings and units (not a slot whose starting objects are none).
    Bool givesStartingObjects(Int slotIndex) const;

    // The money the map gives the slot's player to start with instead of the lobby's (end_map::MapSlotRow's
    // startingMoney, 0 too); nothing for the lobby's: a slot without a row or without a number, and every slot of a map
    // without rules.
    std::optional<UnsignedInt> findStartingMoney(Int slotIndex) const;

    // The first rule the lobby's setup breaks, in words for the player who pressed Start; nothing when it breaks none
    // and for a map without rules.
    std::optional<std::string> findSetupProblem(const LobbySlots& lobbySlots) const;

  private:
    const end_map::MapSlotRow* findMapSlotRow(Int slotIndex) const;

    Bool isComputerController(const end_map::MapSlotRow& mapSlotRow) const;

    // Whether setUpSlots leaves a slot of the row (not the "any" controller's) in this state.
    Bool keepsSetUpState(const end_map::MapSlotRow& mapSlotRow, SlotState slotState) const;

    // The state a slot of the row takes when the lobby sets it up: a computer of its difficulty, or open.
    SlotState defaultState(const end_map::MapSlotRow& mapSlotRow) const;

    SlotState difficultyState(std::string_view difficulty) const;

    Bool isComputerState(SlotState slotState) const;

    // The first item of a list (end_map::SlotRuleValues::listSeparator between its items).
    std::string_view firstListItem(std::string_view list) const;

    Bool listContains(std::string_view list, std::string_view item) const;

    std::span<const end_map::MapSlotRow> mapSlots = {};
    const PlayerTemplateIndexes& playerTemplateIndexes;
};
