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

#include "slot_rules/map_slot_column_names.h"

#include <array>

namespace end_editor {

    namespace {
        constexpr std::array<MapSlotColumn, 10> mapSlotColumns{MapSlotColumn::controller,
                                                               MapSlotColumn::controllerLocked,
                                                               MapSlotColumn::factions,
                                                               MapSlotColumn::factionHidden,
                                                               MapSlotColumn::difficulty,
                                                               MapSlotColumn::difficultyLocked,
                                                               MapSlotColumn::startPositions,
                                                               MapSlotColumn::teams,
                                                               MapSlotColumn::startingObjects,
                                                               MapSlotColumn::startingMoney};
    }

    std::string_view MapSlotColumnNames::name(MapSlotColumn mapSlotColumn) const {
        switch (mapSlotColumn) {
            case MapSlotColumn::controller:
                return "controller";
            case MapSlotColumn::controllerLocked:
                return "controller_locked";
            case MapSlotColumn::factions:
                return "factions";
            case MapSlotColumn::factionHidden:
                return "faction_hidden";
            case MapSlotColumn::difficulty:
                return "difficulty";
            case MapSlotColumn::difficultyLocked:
                return "difficulty_locked";
            case MapSlotColumn::startPositions:
                return "start_positions";
            case MapSlotColumn::teams:
                return "teams";
            case MapSlotColumn::startingObjects:
                return "starting_objects";
            case MapSlotColumn::startingMoney:
                return "starting_money";
        }
        return {};
    }

    std::optional<MapSlotColumn> MapSlotColumnNames::column(std::string_view name) const {
        for (const MapSlotColumn mapSlotColumn: mapSlotColumns) {
            if (this->name(mapSlotColumn) == name) {
                return mapSlotColumn;
            }
        }
        return std::nullopt;
    }
}
