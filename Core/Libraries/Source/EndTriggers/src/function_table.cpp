#include "end_triggers/function_table.h"

#include <algorithm>
#include <array>
#include <limits>

namespace etg {

    namespace {
        using T = ValueType;

        // Logic frames per second (LOGICFRAMES_PER_SECOND): a period in seconds becomes frames at
        // compile time, and the frame count fits an int32.
        constexpr std::int32_t framesPerSecond = 30;
        // Player slots and start positions, 1-based (the engine's MAX_SLOTS).
        constexpr Range playerNumbers{1, 8};
        // DepositAmount and the oil income action: the limit the legacy OIL_DERRICK_SET_INCOME clamps
        // to (ScriptActions.cpp), so that amount * percent / 100 fits an Int.
        constexpr Range depositAmounts{0, 100000};

        constexpr std::array<Parameter, 1> everyParameters{
            Parameter{.name = "seconds",
                      .type = T::integer,
                      .defaultText = "5",
                      .range = Range{1, std::numeric_limits<std::int32_t>::max() / framesPerSecond},
                      .constantOnly = true},
        };
        constexpr std::array<Parameter, 1> areaParameters{
            Parameter{.name = "name",
                      .type = T::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .names = NameKind::area},
        };
        constexpr std::array<Parameter, 2> areaContainsParameters{
            Parameter{.name = "area", .type = T::area, .defaultText = "area(\"\")"},
            Parameter{.name = "unit", .type = T::unit, .defaultText = "event.unit()"},
        };
        constexpr std::array<Parameter, 1> unitParameters{
            Parameter{.name = "unit", .type = T::unit, .defaultText = "event.unit()"},
        };
        constexpr std::array<Parameter, 1> playerParameters{
            Parameter{.name = "number", .type = T::integer, .defaultText = "1", .range = playerNumbers},
        };
        constexpr std::array<Parameter, 1> unitTypeParameters{
            Parameter{.name = "name",
                      .type = T::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .names = NameKind::unitType},
        };
        constexpr std::array<Parameter, 2> minMaxParameters{
            Parameter{.name = "a", .type = T::integer, .defaultText = "0"},
            Parameter{.name = "b", .type = T::integer, .defaultText = "0"},
        };
        constexpr std::array<Parameter, 3> clampParameters{
            Parameter{.name = "value", .type = T::integer, .defaultText = "0"},
            Parameter{.name = "low", .type = T::integer, .defaultText = "0"},
            Parameter{.name = "high", .type = T::integer, .defaultText = "0"},
        };
        constexpr std::array<Parameter, 1> labelParameters{
            Parameter{.name = "label",
                      .type = T::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .names = NameKind::label},
        };
        constexpr std::array<Parameter, 1> triggerParameters{
            Parameter{.name = "name",
                      .type = T::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .names = NameKind::trigger},
        };
        constexpr std::array<Parameter, 2> setIncomeParameters{
            Parameter{.name = "type", .type = T::unitType, .defaultText = "unit_type(\"\")", .everyType = true},
            Parameter{.name = "amount", .type = T::integer, .defaultText = "100", .range = depositAmounts},
        };
        constexpr std::array<Parameter, 2> showIncomeParameters{
            Parameter{.name = "type", .type = T::unitType, .defaultText = "unit_type(\"\")", .everyType = true},
            Parameter{.name = "label", .type = T::text, .defaultText = "label(\"\")"},
        };
        constexpr std::array<Parameter, 1> hideIncomeParameters{
            Parameter{.name = "type", .type = T::unitType, .defaultText = "unit_type(\"\")", .everyType = true},
        };
        constexpr std::array<Parameter, 1> messageParameters{
            Parameter{.name = "text", .type = T::text, .defaultText = "label(\"\")"},
        };
        constexpr std::array<Parameter, 2> enableTriggerParameters{
            Parameter{.name = "trigger", .type = T::trigger, .defaultText = "trigger(\"\")"},
            Parameter{.name = "on", .type = T::boolean, .defaultText = "true"},
        };

        constexpr FunctionInfo event(std::string_view id,
                                     std::string_view category,
                                     std::string_view name,
                                     std::string_view phrase,
                                     std::string_view hint,
                                     std::span<const Parameter> parameters = {},
                                     Responses provides = Responses::none) {
            FunctionInfo info;
            info.id = id;
            info.kind = FunctionKind::event;
            info.category = category;
            info.name = name;
            info.phrase = phrase;
            info.hint = hint;
            info.parameters = parameters;
            info.provides = provides;
            return info;
        }
        constexpr FunctionInfo call(std::string_view id,
                                    std::string_view category,
                                    std::string_view name,
                                    std::string_view phrase,
                                    std::string_view hint,
                                    std::span<const Parameter> parameters,
                                    ValueType returns) {
            FunctionInfo info;
            info.id = id;
            info.kind = FunctionKind::call;
            info.category = category;
            info.name = name;
            info.phrase = phrase;
            info.hint = hint;
            info.parameters = parameters;
            info.returns = returns;
            return info;
        }
        constexpr FunctionInfo constantCall(FunctionInfo info, Builtin builtin = Builtin::none) {
            info.constant = true;
            info.builtin = builtin;
            return info;
        }
        constexpr FunctionInfo response(FunctionInfo info, Responses needs) {
            info.needs = needs;
            return info;
        }
        constexpr FunctionInfo action(std::string_view id,
                                      std::string_view category,
                                      std::string_view name,
                                      std::string_view phrase,
                                      std::string_view hint,
                                      std::span<const Parameter> parameters) {
            FunctionInfo info;
            info.id = id;
            info.kind = FunctionKind::action;
            info.category = category;
            info.name = name;
            info.phrase = phrase;
            info.hint = hint;
            info.parameters = parameters;
            return info;
        }

        // The Hormuz set (13). Ids are stable forever: append new entries, never reorder or remove
        // after release (the FunctionId is the index).
        constexpr std::array<FunctionInfo, 21> functions{
            event("map.init", "Map", "Map initialization", "Map initialization", "Once, when the game starts."),
            event("time.every",
                  "Time",
                  "Periodic event",
                  "Every {0} seconds of game time",
                  "Runs every given number of seconds.",
                  everyParameters),
            event("unit.dies",
                  "Unit",
                  "A unit dies",
                  "A unit dies",
                  "Any object dies; gives the dying unit and its killer.",
                  {},
                  Responses::unit | Responses::killer),
            call("area", "Area", "Area by name", "Area {0}", "A polygon trigger of the map.", areaParameters, T::area),
            call("area.contains",
                 "Area",
                 "Area contains unit",
                 "{0} contains {1}",
                 "Whether the unit's position is inside the area.",
                 areaContainsParameters,
                 T::boolean),
            call("unit.is_structure",
                 "Unit",
                 "Unit is a structure",
                 "{0} is a structure",
                 "Whether the unit is a structure.",
                 unitParameters,
                 T::boolean),
            response(call("event.unit",
                          "Event response",
                          "Triggering unit",
                          "Triggering unit",
                          "The unit of the event being handled.",
                          {},
                          T::unit),
                     Responses::unit),
            response(call("event.killer",
                          "Event response",
                          "Killing unit",
                          "Killing unit",
                          "The unit that killed the dying unit.",
                          {},
                          T::unit),
                     Responses::killer),
            constantCall(call("start_player",
                              "Player",
                              "Player at start position",
                              "Player at start position {0}",
                              "The player who starts at the given start position.",
                              playerParameters,
                              T::player)),
            constantCall(call("player",
                              "Player",
                              "Player",
                              "Player {0}",
                              "The player of the given slot.",
                              playerParameters,
                              T::player)),
            constantCall(call("unit_type",
                              "Unit type",
                              "Unit type by name",
                              "Unit type {0}",
                              "An object type; \"\" means every type with an oil income where a parameter allows it.",
                              unitTypeParameters,
                              T::unitType)),
            constantCall(call("min",
                              "Math",
                              "Minimum",
                              "Min({0}, {1})",
                              "The smaller of two integers.",
                              minMaxParameters,
                              T::integer),
                         Builtin::min),
            constantCall(call("max",
                              "Math",
                              "Maximum",
                              "Max({0}, {1})",
                              "The larger of two integers.",
                              minMaxParameters,
                              T::integer),
                         Builtin::max),
            constantCall(call("clamp",
                              "Math",
                              "Clamp",
                              "{0} clamped to {1}..{2}",
                              "min(max(value, low), high).",
                              clampParameters,
                              T::integer),
                         Builtin::clamp),
            constantCall(call("label",
                              "Text",
                              "String by label",
                              "String {0}",
                              "A string of the map's string table or of the game's.",
                              labelParameters,
                              T::text)),
            constantCall(call("trigger",
                              "Trigger",
                              "Trigger by name",
                              "Trigger {0}",
                              "A trigger of this map.",
                              triggerParameters,
                              T::trigger)),
            action("oil.set_income",
                   "Oil derricks",
                   "Set the income of oil derricks",
                   "Set the income of {0} to {1}",
                   "Writes DepositAmount of the type, or of every type.",
                   setIncomeParameters),
            action("oil.show_income",
                   "Oil derricks",
                   "Show the oil income",
                   "Show the income of {0} as {1}",
                   "Shows the income per payout of the type on screen.",
                   showIncomeParameters),
            action("oil.hide_income",
                   "Oil derricks",
                   "Hide the oil income",
                   "Hide the income of {0}",
                   "Removes the income display of the type.",
                   hideIncomeParameters),
            action("message.all",
                   "Message",
                   "Message to all players",
                   "Show {0} to all players",
                   "A message line for every player.",
                   messageParameters),
            action("trigger.enable",
                   "Trigger",
                   "Turn a trigger on or off",
                   "Turn {0} on: {1}",
                   "Turns the trigger on or off.",
                   enableTriggerParameters),
        };

        constexpr std::array<ValueType, 1> depositKeys{T::unitType};
        constexpr std::array<PredefinedVariableInfo, 1> variables{
            PredefinedVariableInfo{.name = "DepositAmount",
                                   .category = "Oil derricks",
                                   .displayName = "Deposit amount",
                                   .hint = "What an object of the type pays per payout, before upgrade boosts; one "
                                           "value for every player.",
                                   .type = T::integer,
                                   .keys = depositKeys,
                                   .range = depositAmounts},
        };

        constexpr FunctionTable table{functions, variables};
    }

    std::optional<FunctionId> FunctionTable::find(std::string_view id) const {
        const auto found = std::find_if(this->functions.begin(), this->functions.end(), [id](const FunctionInfo& f) {
            return f.id == id;
        });
        if (found == this->functions.end()) {
            return std::nullopt;
        }
        return static_cast<FunctionId>(found - this->functions.begin());
    }

    const PredefinedVariableInfo* FunctionTable::findVariable(std::string_view name) const {
        const auto found =
            std::find_if(this->variables.begin(), this->variables.end(), [name](const PredefinedVariableInfo& v) {
                return v.name == name;
            });
        return found == this->variables.end() ? nullptr : &*found;
    }

    const FunctionTable& functionTable() {
        return table;
    }
}
