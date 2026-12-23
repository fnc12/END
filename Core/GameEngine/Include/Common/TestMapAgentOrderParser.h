/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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


// Reads one line of -testMapAgent's player (Common/TestMapAgentChannel.h) into orders. The line is orders separated by
// ';', each words separated by spaces, the objects as ids joined by '+':
//   move <ids> <x> <y>          attackmove <ids> <x> <y>          attack <ids> <target id>
//   stop <ids>                  wait (no order)                   quit (the player leaves the game)
// An empty line is "wait". Standalone (no engine types): Tests/Catch2/test_map_agent_order_parser_tests.cpp.

#pragma once

#include "Common/TestMapAgentOrderList.h"

#include <optional>
#include <string_view>
#include <vector>

class TestMapAgentOrderParser {
  public:
    TestMapAgentOrderList parseLine(std::string_view line) const;

    // One order of the line; an error text is added to orderList when it is none.
    void parseOrder(std::string_view text, TestMapAgentOrderList& orderList) const;

    // "12+15" -> {12, 15}; nothing when a part is no id.
    std::optional<std::vector<std::uint32_t>> parseIds(std::string_view text) const;

    std::optional<std::uint32_t> parseId(std::string_view text) const;

    std::optional<float> parseCoordinate(std::string_view text) const;

    // The words of `text` between runs of spaces and tabs.
    std::vector<std::string_view> words(std::string_view text) const;
};
