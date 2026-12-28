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

#include <string>

namespace end_editor {

    // "map.rules.set\tvictory\t<engine|triggers>", "map.rules.set\tgeneral_powers\t<on|off>",
    // "map.rules.set\tradar\t<normal|on>": a rule of the whole map (map_rules). Victory by the engine, the general's
    // powers on and the radar normal are what a map without the rule has, so they remove the row.
    struct SetMapRule {
        std::string key;
        std::string value;

        bool operator==(const SetMapRule&) const = default;
    };
}
