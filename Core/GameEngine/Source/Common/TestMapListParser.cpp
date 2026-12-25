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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapListParser.h"

std::vector<std::string> TestMapListParser::items(std::string_view list) const {
    std::vector<std::string> items;
    while (!list.empty()) {
        const size_t semicolon = list.find(';');
        items.emplace_back(list.substr(0, semicolon));
        list.remove_prefix(semicolon == std::string_view::npos ? list.size() : semicolon + 1);
    }
    return items;
}

std::vector<std::vector<std::string>> TestMapListParser::orders(std::string_view list) const {
    std::vector<std::vector<std::string>> orders(1);
    orders.back().emplace_back();
    for (const char character: list) {
        if (character == ';') {
            orders.emplace_back();
            orders.back().emplace_back();
        } else if (character == ',') {
            orders.back().emplace_back();
        } else {
            orders.back().back().push_back(character);
        }
    }
    return orders;
}

std::vector<std::string> TestMapListParser::names(std::string_view list) const {
    std::vector<std::string> names;
    while (!list.empty()) {
        const size_t plus = list.find('+');
        names.emplace_back(list.substr(0, plus));
        list.remove_prefix(plus == std::string_view::npos ? list.size() : plus + 1);
    }
    return names;
}
