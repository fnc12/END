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

// -testMapAgent <frames>: a program plays the -headless test map as the local player, through the game's own
// orders (Common/TestMap.h). Every that many logic frames the game writes what the player sees to `output`, one line
// "AGENT_VIEW {json}", and waits for one line of orders from `input` (TestMapAgentOrderParser); the orders go through the
// message stream as the clicks do, so the game's replay of the run has them and plays the same game.
//
// The view is what a person sees on the screen, not the logic's numbers: each object of the local player and each
// other object it sees (clear of the shroud and the fog, and not stealthed unless detected), by id, script name,
// template, side (own, enemy, neutral, ally), position rounded to 10 world units, the colour of its health bar
// (HealthBarBand: green, yellow, red), how damaged it looks (pristine, damaged, badly), whether it is moving, attacking,
// hidden (an own stealthed object), detected, inside a building or transport, and whether it was hit in the last second.
// It also lists the own objects lost since the last view, what the last orders did, and the values of the map's
// script counters named by -testMapAgentCounters ("MissionState;Captured"): the map tells its outcome through them.
//
// End of `input` or the order "quit" ends the run: TestMap::runFrames stops at that frame.

#pragma once

#include "Common/HealthBarBand.h"
#include "Common/TestMapAgentOrder.h"
#include "Common/TestMapAgentOrderParser.h"

#include <iosfwd>
#include <set>
#include <string>
#include <string_view>
#include <vector>

class Object;
class Player;

class TestMapAgentChannel {
  public:
    TestMapAgentChannel(std::istream& input,
                        std::ostream& output,
                        UnsignedInt intervalFrames,
                        std::string_view counterNames);

    // Once per logic frame: at every intervalFrames-th frame the view out and the orders in.
    void update(UnsignedInt frame);

    Bool hasQuit() const;

  private:
    std::string view(UnsignedInt frame, const Player& localPlayer);
    std::string objectView(const Object& viewedObject, const Player& localPlayer, UnsignedInt frame) const;
    Bool isSeenBy(const Object& viewedObject, const Player& localPlayer) const;
    Bool isShown(const Object& viewedObject) const;
    std::string apply(const TestMapAgentOrder& order, const Player& localPlayer);
    std::string quoted(std::string_view text) const;

    std::istream& input;
    std::ostream& output;
    UnsignedInt intervalFrames;
    std::vector<std::string> counterNames;
    std::set<UnsignedInt> ownObjectIds;  // the own objects of the last view, for the lost ones
    std::vector<std::string> orderResults;  // what the last line's orders did, for the next view
    Bool quit = FALSE;
    const TestMapAgentOrderParser orderParser{};
    const HealthBarBand healthBarBand{};
};
