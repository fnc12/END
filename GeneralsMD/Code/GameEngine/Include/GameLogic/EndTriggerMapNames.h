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

#include "end_triggers/map_names.h"

#include <string_view>

class EndTriggerFunctions;

// The names of the map being loaded, for the END trigger checker at load (END-TRIGGERS-DESIGN.md 5.4):
// its areas (polygon triggers), the object types after its INI layer, the string labels of its map
// strings and the game's, the names of its placed objects (their objectName) and of its waypoints, and the sides of the
// game's player templates.
class EndTriggerMapNames : public etg::MapNames {
  public:
    explicit EndTriggerMapNames(const EndTriggerFunctions& endTriggerFunctions);

    bool hasArea(std::string_view name) const override;

    bool hasObjectType(std::string_view name) const override;

    bool hasLabel(std::string_view label) const override;

    bool hasObjectName(std::string_view name) const override;

    bool hasWaypointName(std::string_view name) const override;

    bool hasSide(std::string_view name) const override;

  private:
    const EndTriggerFunctions& endTriggerFunctions;
};
