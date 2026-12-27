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

// The names of the map being loaded (see EndTriggerMapNames.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggerMapNames.h"

#include "GameClient/GameText.h"
#include "GameLogic/EndTriggerFunctions.h"

#include <string>

EndTriggerMapNames::EndTriggerMapNames(const EndTriggerFunctions& endTriggerFunctions) :
    endTriggerFunctions(endTriggerFunctions) {}

bool EndTriggerMapNames::hasArea(std::string_view name) const {
    return this->endTriggerFunctions.findArea(name) != nullptr;
}

bool EndTriggerMapNames::hasObjectType(std::string_view name) const {
    return this->endTriggerFunctions.findObjectType(name) != nullptr;
}

bool EndTriggerMapNames::hasObjectName(std::string_view name) const {
    return this->endTriggerFunctions.hasPlacedObjectNamed(name);
}

bool EndTriggerMapNames::hasWaypointName(std::string_view name) const {
    return this->endTriggerFunctions.findWaypoint(name) != nullptr;
}

bool EndTriggerMapNames::hasSide(std::string_view name) const {
    return this->endTriggerFunctions.sideOf(name) != -1;
}

bool EndTriggerMapNames::hasLabel(std::string_view label) const {
    if (TheGameText == nullptr) {
        return false;
    }
    Bool exists = FALSE;
    TheGameText->fetch(AsciiString(std::string(label).c_str()), &exists);
    return exists;
}
