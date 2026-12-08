#pragma once

#include <cstdint>

namespace etg {

    // The functions of the table the trigger library computes itself rather than the engine: min, max
    // and clamp (the checker folds them from constant arguments, the virtual machine computes them the
    // same way, arithmetic.h), the events the virtual machine schedules (map.init, time.every), the
    // event responses, trigger("Name") and label("MAP:...") (resolved by the compiler) and
    // trigger.enable (the process).
    enum class Builtin : std::uint8_t {
        none,
        minimum,
        maximum,
        clamp,
        mapInitialization,
        periodic,
        eventObject,
        eventKiller,
        eventDeathType,
        eventKillScored,
        trigger,
        label,
        enableTrigger,
        eventAttacker,
        eventAttackingPlayer,
    };

    // Whether the checker folds a call of it from folded arguments: min, max, clamp.
    constexpr bool isFoldable(Builtin builtin) {
        return builtin == Builtin::minimum || builtin == Builtin::maximum || builtin == Builtin::clamp;
    }
}
