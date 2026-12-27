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

#include "Common/AsciiString.h"
#include "GameLogic/GameMode.h"
#include "GameNetwork/GameInfo.h"

#include "end_map/map_slot_row.h"

#include <optional>
#include <span>
#include <string_view>

class LobbySlotRules;
class MapMetaData;
class TestMapAIDifficulties;
class TestMapListParser;
struct TestMapSettings;

// -testMap (Common/TestMap.h): finds the test map in the map list and queues its game, a skirmish of the settings'
// players or a single player mission.
class TestMapGameStarter {
  public:
    TestMapGameStarter(const TestMapListParser& testMapListParser, const TestMapAIDifficulties& testMapAIDifficulties);

    // The map's cache entry, read again from its file: a map saved over with the same size (an editor
    // that moved a start waypoint) would otherwise keep its old start positions and CRC, because the
    // cache compares only the file size. Null when there is no such map (or no map cache).
    const MapMetaData* findMap(const AsciiString& name) const;

    // Queues the new game of the map: through TheMessageStream when the client runs, straight to
    // TheCommandList in -headless mode (the message stream is not processed there).
    void startGame(const MapMetaData& mapMetaData, const TestMapSettings& testMapSettings, bool toCommandList) const;

    // The name the map list shows for the map (MapCache's display
    // name, from its map.str or the game's strings), printed as UTF-8.
    // Which name: "map_name" (the map read now) or "map_list_name" (the
    // skirmish list's entry before the test reads the map again, from MapCache.ini when the map is cached).
    void printMapName(const MapMetaData& mapMetaData, std::string_view kind) const;

    // The path with each '/' and '\' as `separator`.
    AsciiString withSeparator(const AsciiString& path, char separator) const;

    // An AI slot of -testMapAIDifficulty (0 easy, 2 hard, anything else medium).
    SlotState aiSlotState(Int difficulty) const;

    // The game slot's team number of -testMapTeam's text (1-based, as the lobby shows it): 0 to 3 for "1" to "4", -1
    // (no team) for an empty text or "0", none for any other text (not a whole decimal number, or a team the game does
    // not have).
    std::optional<Int> teamNumberOf(std::string_view team) const;

    // teamNumberOf's team number, or -1 (no team) after a "TEST_MAP unknown team ..." line for a text it refuses.
    Int teamNumberOrNoTeam(std::string_view team) const;

    // How many AI slots -testMapAI may fill: the map's start positions - 1 (all of them when the local player observes
    // and takes none), or on a map with slot rules (MapMetaData::mapSlots) its slots - 1; at most the lobby's slots - 1.
    Int maximumAICount(Int startPositions, std::span<const end_map::MapSlotRow> mapSlots, bool localObserves) const;

    // The game slot's start position (from 0, -1 random) of a 1-based setting (-testMapStart, -testMapAIStart; 0
    // random): -1 for a position the map does not have, and always for a slot its slot rules give no start position.
    Int
    slotStartPosition(Int slotIndex, Int startPosition, Int startPositions, const LobbySlotRules& lobbySlotRules) const;

    // Whether -testMapFaction's name is "observer" (any case): the local seat observes.
    bool observes(const AsciiString& faction) const;

    // The playable faction's PlayerTemplate index, PLAYERTEMPLATE_OBSERVER for "observer" (observes),
    // PLAYERTEMPLATE_RANDOM for "Random" or an unknown name.
    Int factionIndex(const AsciiString& name) const;

  private:
    void appendNewGame(bool toCommandList, GameMode mode) const;

    const TestMapListParser& testMapListParser;
    const TestMapAIDifficulties& testMapAIDifficulties;
};
