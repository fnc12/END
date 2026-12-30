#pragma once

#include <cstdint>

namespace etg {

    // The functions of the table the trigger library computes itself rather than the engine: min, max
    // and clamp (the checker folds them from constant arguments, the virtual machine computes them the
    // same way, arithmetic.h), no_object() (the constant 0, the engine's INVALID_ID), no_position() (the
    // constant noPositionValue, position.h), distance (arithmetic.h), the events the virtual machine schedules
    // (map.init, time.every), fixed(n), math.deg_to_rad and math.rad_to_deg (arithmetic.h), the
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
        noObject,
        noPosition,
        distance,
        fixedOfInteger,
        waitSeconds,
        degreesToRadians,
        radiansToDegrees,
        eventPlayer,
    };

    // The value of no_object(): the object ID that names no object (the engine's INVALID_ID).
    inline constexpr std::int32_t noObjectValue = 0;

    // Whether the checker folds a call of it from folded arguments: min, max, clamp, no_object(), no_position(),
    // fixed(n).
    constexpr bool isFoldable(Builtin builtin) {
        return builtin == Builtin::minimum || builtin == Builtin::maximum || builtin == Builtin::clamp ||
               builtin == Builtin::noObject || builtin == Builtin::noPosition || builtin == Builtin::fixedOfInteger;
    }
}
