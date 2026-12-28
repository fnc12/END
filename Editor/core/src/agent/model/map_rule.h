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

namespace end_editor::agent {

    // A rule of the whole open map (map_rules), GET /map/slots: victory = triggers (no row: victory by the engine),
    // general_powers = off (no row: the general's powers as always), radar = on (no row: the radar as always).
    struct MapRule {
        std::string key;
        std::string value;

        bool operator==(const MapRule&) const = default;
    };
}
