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
    // files store), its GUI category, name, phrase and hint, the "?" help of an engine term, its
    // parameters and result, and the games that have it.
    struct FunctionEntry {
        std::string_view id{};  // stable forever: object.did_die, oil.set_income
        FunctionKind functionKind = FunctionKind::call;
        std::string_view category{};  // GUI grouping
        std::string_view name{};  // GUI list
        std::string_view phrase{};  // GUI line, {0} {1} ... are the parameters
        std::string_view hint{};
        // An engine term (an event at an engine moment, KindOf, ObjectStatus, DeathType): what it is in
        // the engine, in plain words, and where it comes from; "" for the rest. The editor's "?".
        std::string_view help{};
        std::span<const Parameter> parameters{};
        ValueType returnValueType = ValueType::integer;  // calls only
        Responses providedResponses = Responses::none;  // events: the event responses they give
        Responses neededResponses = Responses::none;  // event response calls: what the events must give
        bool constant = false;  // known at load when its arguments are constants (start_player(1))
        // A lookup by constant arguments that reads the game's state, so it is called each time it runs and
        // never linked at the load (object_named: the map's objects do not exist yet when the set links).
        bool evaluatedAtRunTime = false;
        // A call that also stands as an action line, its result dropped: one that makes something and gives it
        // (object.create). Every other call is refused as an action line.
        bool usableAsAction = false;
        Builtin builtin = Builtin::none;
        GameSet gameSet = GameSet::both;
    };
}
