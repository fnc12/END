#pragma once

// What the engine gives the virtual machine (END-TRIGGERS-DESIGN.md 4): the implementations of the
// function table's entries that are not builtins (areas, objects, players, object types, the oil
// actions, messages) and the live values behind the predefined variables. The engine implements it
// on its objects; the tests mock it. Every value is an int32 cell (instruction.h).

#include "function_id.h"
#include "link_request.h"
#include "program.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace etg {

    class EngineFunctions {
      public:
        virtual ~EngineFunctions() = default;

        // The value of a constant call for this game, once per load: an area by name, an object
        // type, the player at a start position.
        virtual std::int32_t link(const LinkRequest& linkRequest) = 0;

        // A call of a value or an action with its arguments (a text argument is an index into the
        // program's text constants). An action returns 0. An action may raise engine events while it
        // runs (later: one that kills an object); the engine passes them to VirtualMachine::raiseEvent at
        // once, which runs their triggers inside this call.
        virtual std::int32_t
        call(const Program& program, FunctionId functionId, std::span<const std::int32_t> arguments) = 0;

        // The value of a predefined variable (its index in the function table's predefined
        // variables) with its keys; none when the keys have no value (an object type without one).
        virtual std::optional<std::int32_t> readPredefinedVariable(std::size_t predefinedVariableIndex,
                                                                   std::span<const std::int32_t> keys) = 0;

        // Writes it (the value is in its range); false when the keys have no value.
        virtual bool writePredefinedVariable(std::size_t predefinedVariableIndex,
                                             std::span<const std::int32_t> keys,
                                             std::int32_t value) = 0;

        // Whether the object of that ID is still in the game: a run resumed after a wait gives no object (0) for an
        // object of its event's responses that is gone.
        virtual bool hasObject(std::int32_t objectId) = 0;
    };
}
