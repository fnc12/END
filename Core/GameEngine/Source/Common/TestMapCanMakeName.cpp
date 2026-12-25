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

#include "Common/TestMapCanMakeName.h"

std::string_view TestMapCanMakeName::nameOf(CanMakeType canMakeType) const {
    switch (canMakeType) {
        case CANMAKE_OK:
            return "ok";
        case CANMAKE_NO_PREREQ:
            return "no_prereq";
        case CANMAKE_NO_MONEY:
            return "no_money";
        case CANMAKE_FACTORY_IS_DISABLED:
            return "factory_is_disabled";
        case CANMAKE_QUEUE_FULL:
            return "queue_full";
        case CANMAKE_PARKING_PLACES_FULL:
            return "parking_places_full";
        case CANMAKE_MAXED_OUT_FOR_PLAYER:
            return "maxed_out_for_player";
    }
    return "unknown";
}
