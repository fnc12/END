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

#include "Lib/BaseType.h"

#include "GameLogic/EndTriggerOrder.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

class AIUpdateInterface;
class Object;

// The orders of the END triggers (object.attack, object.stop, object.move_to; END-SANDWORM-PLAN.md 6.3; the
// attack-moves object.attack_move_to and object.attack_move_path, END-CORRIDORS C11), kept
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
// attack, an enemy its weapons can hit; an attack-move is the player's A-click (aiAttackMoveToPosition, its temporary
// weapon lock released) or the same along a linked waypoint path (aiAttackFollowWaypointPath; consecutive orders along
// the same path, as a wave's, go as one AIGroup that keeps its units side by side: givePathAsGroup; with
// object.attack_move_path_ahead they go on ahead after a fight, not back to their waypoint). An order whose object
// (or target) no longer resolves, is dead or DESTROYED, whose object is inside a transport, a building or a tunnel (a
// player cannot select it there) or has no AI, does nothing; so does an attack of the object itself, of an ally or of
// a neutral, a move to no position and a path from no waypoint.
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

    // The end of the run of orders from first on that go along one path as a group: consecutive path orders of one
    // kind (object.attack_move_path or object.attack_move_path_ahead) from the same waypoint (first + 1 for any other
    // order).
    std::size_t endOfPathRun(const std::vector<EndTriggerOrder>& orders, std::size_t first) const;

    // Gives a run of path orders (endOfPathRun) to their units as one AIGroup; fewer than two units that may take
    // orders take them one by one, as give does.
    void givePathAsGroup(std::span<const EndTriggerOrder> pathOrders) const;

    // The object of an object value that may be given an order now: living, not inside anything, with an AI.
    Object* orderableObjectOf(std::int32_t objectValue) const;

    // The point of a position cell on the ground there (as object.create places an object).
    Coord3D groundPointOf(std::int32_t positionCell) const;

    // What an attack-move does before it is given, as EA's scripts before a move and the player's attack-move: the
    // temporary weapon lock released, the waypoint queue cleared, out of its group, the normal locomotor set.
    void prepareForScriptMove(Object& orderedObject, AIUpdateInterface& aiUpdateInterface) const;

    // The object of an object value that may still be given orders: it resolves, is not dead and not DESTROYED.
    Object* livingObjectOf(std::int32_t objectValue) const;

    std::vector<EndTriggerOrder> waitingOrders;
};
