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

#include "GameLogic/EndTriggerOrder.h"

#include <vector>

class Object;

// The orders of the END triggers (object.attack, object.stop, object.move_to; END-SANDWORM-PLAN.md 6.3), kept
// until the engine is at a safe point to give them. A trigger of an object event runs inside the engine's own work
// (Object::attemptDamage inside the attacker's weapon, inside its AI state; Object::onDie), where a change of an
// AI state would delete the state machine that is running (AIAttackState::onExit deletes its attack machine). So
// every order waits: GameLogic::update gives them right after the script engine's update (the trigger pass) and
// again at the end of the logic frame, in the order they were given, on every computer at the same point of the
// frame. Nothing waits from one frame to the next, so the orders are neither saved nor in the logic CRC; once given
// they live in the objects' AI state, which is.
//
// Giving one is what EA's scripts do (ScriptActions: NAMED_STOP, MOVE_NAMED_UNIT_TO) with CMD_FROM_SCRIPT; the
// attack is the player's right click (aiAttackObject, not forced): only a target the player could order the object to
// attack, an enemy its weapons can hit. An order whose object (or target) no longer resolves, is dead or DESTROYED,
// whose object is inside a transport, a building or a tunnel (a player cannot select it there) or has no AI, does
// nothing; so does an attack of the object itself, of an ally or of a neutral, and a move to no position.
class EndTriggerOrders {
  public:
    void add(const EndTriggerOrder& endTriggerOrder);

    // Gives every waiting order, then forgets them; the orders given meanwhile (an order may raise an event) too.
    void giveAll();

    // Forgets the waiting orders (a new map).
    void clear();

    bool isEmpty() const;

  private:
    void give(const EndTriggerOrder& endTriggerOrder) const;

    // The object of an object value that may still be given orders: it resolves, is not dead and not DESTROYED.
    Object* livingObjectOf(std::int32_t objectValue) const;

    std::vector<EndTriggerOrder> waitingOrders;
};
