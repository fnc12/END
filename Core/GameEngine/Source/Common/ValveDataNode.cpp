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

// GeneralsX @feature fnc12 08/12/2026 One entry of a Valve KeyValues text file (Common/ValveDataNode.h).

#include "Common/ValveDataNode.h"

#include <algorithm>
#include <cctype>

namespace {
    bool equalsWithoutCase(std::string_view left, std::string_view right) {
        return left.size() == right.size() &&
               std::equal(left.begin(), left.end(), right.begin(), [](char leftCharacter, char rightCharacter) {
                   return std::tolower(static_cast<unsigned char>(leftCharacter)) ==
                          std::tolower(static_cast<unsigned char>(rightCharacter));
               });
    }

    const std::vector<ValveDataNode> noChildren;
}

const ValveDataNode* ValveDataNode::child(std::string_view childKey) const {
    for (const ValveDataNode& valveDataNode: this->children()) {
        if (equalsWithoutCase(valveDataNode.key, childKey)) {
            return &valveDataNode;
        }
    }
    return nullptr;
}

const std::vector<ValveDataNode>& ValveDataNode::children() const {
    if (const std::vector<ValveDataNode>* block = std::get_if<std::vector<ValveDataNode>>(&this->value)) {
        return *block;
    }
    return noChildren;
}

std::optional<std::string_view> ValveDataNode::text() const {
    if (const std::string* string = std::get_if<std::string>(&this->value)) {
        return std::string_view(*string);
    }
    return std::nullopt;
}
