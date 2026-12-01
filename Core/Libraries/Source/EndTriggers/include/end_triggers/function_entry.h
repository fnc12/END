#pragma once

#include "builtin.h"
#include "function_kind.h"
#include "game_set.h"
#include "parameter.h"
#include "responses.h"
#include "value_type.h"

#include <span>
#include <string_view>

namespace etg {

    // An event, a call (returns a value) or an action of the function table: its stable id (what
    // files store), its GUI category, name, phrase and hint, its parameters and result, and the
    // games that have it.
    struct FunctionEntry {
        std::string_view id{};  // stable forever: unit.dies, oil.set_income
        FunctionKind functionKind = FunctionKind::call;
        std::string_view category{};  // GUI grouping
        std::string_view name{};  // GUI list
        std::string_view phrase{};  // GUI line, {0} {1} ... are the parameters
        std::string_view hint{};
        std::span<const Parameter> parameters{};
        ValueType returnValueType = ValueType::integer;  // calls only
        Responses providedResponses = Responses::none;  // events: the event responses they give
        Responses neededResponses = Responses::none;  // event response calls: what the events must give
        bool constant = false;  // known at load when its arguments are constants (start_player(1))
        Builtin builtin = Builtin::none;
        GameSet gameSet = GameSet::both;
    };
}
