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

#include "end_map/map_content.h"
#include "end_map/map_slot_row.h"

#include <span>

// The slot rules (end_map::MapSlotRow) a game starts with. A new game: the rules of the map the lobby chose, as the
// map cache read them (what the lobby showed and checked). A save game's load: the rules of the map the save carries
// (the END map file it embeds, opened as the game's map), never those of an installed map of the same name: the load
// must not depend on that map being there, nor on its version (a newer version may have other slots).
class GameStartMapSlotRows {
  public:
    // loadedMapContent is the opened map of the game (nullptr when none is open).
    std::span<const end_map::MapSlotRow> find(bool loadingSaveGame,
                                              const end_map::MapContent* loadedMapContent,
                                              std::span<const end_map::MapSlotRow> lobbyMapSlotRows) const;
};
