#pragma once

#include <cstdint>

namespace etg {

    // The version of the compiler, the instruction set and the virtual machine's rules (the
    // instruction budget, the order of a pass, when engine events run). A bytecode cache entry of
    // another version is not used. 2: engine events run their triggers when they are raised, not in
    // the next pass. 3: the object events of the engine (object.did_die, which was unit.dies,
    // object.will_destroy, object.did_destroy) and the engine enumerations as value types (kind_of,
    // object_status, death_type); LoadEventResponse loads event.death_type() and event.kill_scored().
    // 4: object.did_take_damage; LoadEventResponse loads event.attacker() and event.attacking_player().
    // 5: object variables; no_object() (the constant 0) and object_named, called when it runs, never linked;
    // position variables, no_position(), waypoint (linked), object.position and distance (computed by the library);
    // object.create, a call that may stand as an action line (its result is dropped); the action player.defeat;
    // the orders object.attack, object.stop and object.move_to; the side and difficulty values: side and difficulty
    // (linked), player.side, player.difficulty and player.are_allies; the attack-move orders object.attack_move_to and
    // object.attack_move_path; fixed numbers: decimal literals and fixed variables, ApplyFixedOperator for their + - * /,
    // and fixed(n) (computed by the library); wait(seconds): Suspend, runs that wait in the process and resumed in the
    // pass after the periodic triggers, RuntimeErrorKind::tooManyWaits; the event object.did_finish_fight, the calls
    // object.facing_angle and object.current_waypoint, math.deg_to_rad and math.rad_to_deg (computed by the library);
    // the actions sound.play, sound.play_for, sound.play_at, music.play, music.restore and camera.move_to; the event
    // player.did_gain_level (LoadEventResponse loads event.player()), player.level, object.set_max_health and
    // object.set_damage_bonus; player.add_money, player.money and player.set_cash_bounty; the event
    // object.did_buy_item and the call object.item_charges; player.take_inventory and player.give_inventory; the action
    // object.select.
    inline constexpr std::uint32_t virtualMachineVersion = 5;

    // The instructions one run of a trigger may execute (END-TRIGGERS-DESIGN.md 9.5).
    inline constexpr std::uint32_t defaultInstructionBudget = 100000;

    // The runs that may be in progress at once (END-TRIGGERS-DESIGN.md 9.1): an engine event raised
    // inside this many nested runs runs no trigger, and the innermost run fails with
    // RuntimeErrorKind::eventDepth.
    inline constexpr std::uint32_t maximumNestedRuns = 8;
}
