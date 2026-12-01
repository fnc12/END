#pragma once

// The function table (END-TRIGGERS-DESIGN.md, 11): what WC3's TriggerData.txt and
// TriggerStrings.txt are together, compiled into the library. Each entry describes an event, a call
// (returns a value) or an action: its stable id (what files store), its GUI category, name, phrase
// and hint, its parameters and result, and which games have it. The predefined variables (8) are
// in the same table. The engine pairs each entry with its implementation by FunctionId (a later
// phase); the editor reads the table from here.

#include "model.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace etg {

    enum class FunctionKind : std::uint8_t { event, call, action };

    // The game data a map is for (11.2); an entry lists the games it exists for.
    enum class Game : std::uint8_t { zeroHour, generals };
    enum class GameSet : std::uint8_t { zeroHour = 1, generals = 2, both = 3 };
    constexpr bool contains(GameSet set, Game game) {
        return (static_cast<std::uint8_t>(set) & (1u << static_cast<std::uint8_t>(game))) != 0;
    }

    // Event responses: what an event provides and what an event response call needs.
    enum class Responses : std::uint8_t { none = 0, unit = 1, killer = 2 };
    constexpr Responses operator|(Responses a, Responses b) {
        return static_cast<Responses>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
    }
    constexpr Responses operator&(Responses a, Responses b) {
        return static_cast<Responses>(static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
    }

    // What a text parameter names: its argument must be a text literal, and the name must exist.
    enum class NameKind : std::uint8_t { none, area, unitType, label, trigger };

    // Functions whose value the checker can fold from constant arguments (the VM computes them the
    // same way).
    enum class Builtin : std::uint8_t { none, min, max, clamp };

    struct Range {
        std::int32_t min = 0;
        std::int32_t max = 0;
    };

    struct Parameter {
        std::string_view name{};
        ValueType type = ValueType::integer;
        std::string_view defaultText{};  // the GUI's default argument, in the text form
        std::optional<Range> range{};  // a constant argument outside it is an error
        bool constantOnly = false;  // the argument must be a constant (known at load)
        bool everyType = false;  // a unit type parameter that takes unit_type("") (every type)
        NameKind names = NameKind::none;
    };

    struct FunctionInfo {
        std::string_view id{};  // stable forever: unit.dies, oil.set_income
        FunctionKind kind = FunctionKind::call;
        std::string_view category{};  // GUI grouping
        std::string_view name{};  // GUI list
        std::string_view phrase{};  // GUI line, {0} {1} ... are the parameters
        std::string_view hint{};
        std::span<const Parameter> parameters{};
        ValueType returns = ValueType::integer;  // calls only
        Responses provides = Responses::none;  // events: the event responses they give
        Responses needs = Responses::none;  // event response calls: what the trigger's events must give
        bool constant = false;  // known at load when its arguments are constants (start_player(1))
        Builtin builtin = Builtin::none;
        GameSet games = GameSet::both;
    };

    // A reference to a live engine value (8.1): DepositAmount[unitType].
    struct PredefinedVariableInfo {
        std::string_view name{};  // CamelCase
        std::string_view category{};
        std::string_view displayName{};
        std::string_view hint{};
        ValueType type = ValueType::integer;
        std::span<const ValueType> keys{};
        std::optional<Range> range{};  // a constant written outside it is an error, at run time too
        bool writable = true;
        GameSet games = GameSet::both;
    };

    struct FunctionTable {
        std::span<const FunctionInfo> functions{};  // FunctionId = index
        std::span<const PredefinedVariableInfo> variables{};

        std::optional<FunctionId> find(std::string_view id) const;
        const PredefinedVariableInfo* findVariable(std::string_view name) const;
        const FunctionInfo& operator[](FunctionId function) const {
            return this->functions[function];
        }
    };

    // The built-in table: the first map's set (Strait of Hormuz, 13).
    const FunctionTable& functionTable();
}
