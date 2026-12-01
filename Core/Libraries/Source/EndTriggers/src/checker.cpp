#include "end_triggers/checker.h"

#include "end_triggers/arithmetic.h"
#include "end_triggers/text_form.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace etg {

    bool MapNames::hasArea(std::string_view) const {
        return true;
    }
    bool MapNames::hasUnitType(std::string_view) const {
        return true;
    }
    bool MapNames::hasLabel(std::string_view) const {
        return true;
    }

    namespace {
        // What is known of an expression before the game runs: none (a run-time value), constant
        // (known at load: unit_type("X"), start_player(1), a text) or folded (an integer or boolean
        // computed here).
        enum class Constness : std::uint8_t { none, constant, folded };

        struct Info {
            std::optional<ValueType> type{};  // none: an error was reported below, report nothing more
            Constness constness = Constness::none;
            std::int32_t value = 0;  // folded: the integer, or 0/1
        };

        // The folded values of a builtin's arguments (min, max, clamp).
        using Folded = std::array<std::int32_t, 3>;

        Constness weakest(Constness a, Constness b) {
            return std::min(a, b);
        }

        std::string quote(std::string_view name) {
            return "'" + std::string(name) + "'";
        }

        const char* kindName(FunctionKind kind) {
            switch (kind) {
                case FunctionKind::event:
                    return "an event";
                case FunctionKind::call:
                    return "a value";
                default:
                    return "an action";
            }
        }

        std::string ordinal(std::size_t index) {
            return "argument " + std::to_string(index + 1);
        }

        // The variable types of format version 1: what the first map needs, and player for
        // start_player(N) (5.4). The other types have no constant to start from yet.
        bool isVariableType(ValueType type) {
            return type == ValueType::integer || type == ValueType::boolean || type == ValueType::player;
        }

        class Checker {
          public:
            Checker(const TriggerMap& map, const CheckOptions& options) :
                map(map), table(options.table ? *options.table : functionTable()), game(options.game),
                names(options.names ? *options.names : defaultNames) {}

            std::vector<Error> run() {
                this->categories();
                this->variables();
                this->initials();
                for (std::size_t i = 0; i < this->map.triggers.size(); ++i) {
                    this->trigger(i);
                }
                return std::move(this->errors);
            }

          private:
            static const MapNames defaultNames;

            const TriggerMap& map;
            const FunctionTable& table;
            Game game;
            const MapNames& names;
            std::vector<Error> errors;
            std::optional<std::size_t> currentTrigger;
            Responses provided = Responses::none;

            void report(ErrorKind kind, SourceSpan span, std::string message) {
                this->errors.push_back(Error{kind, span, std::move(message), this->currentTrigger});
            }
            std::string text(const Expression& expression) const {
                std::string out;
                print(expression, out, this->table);
                return out;
            }

            const Variable* userVariable(std::string_view name) const {
                const auto found =
                    std::find_if(this->map.variables.begin(), this->map.variables.end(), [name](const Variable& v) {
                        return v.name == name;
                    });
                return found == this->map.variables.end() ? nullptr : &*found;
            }
            bool hasTrigger(std::string_view name) const {
                return std::any_of(this->map.triggers.begin(), this->map.triggers.end(), [name](const Trigger& t) {
                    return t.name == name;
                });
            }
            bool hasCategory(std::string_view name) const {
                return std::any_of(this->map.categories.begin(), this->map.categories.end(), [name](const Category& c) {
                    return c.name == name;
                });
            }

            void categories() {
                for (auto it = this->map.categories.begin(); it != this->map.categories.end(); ++it) {
                    if (it->name.empty()) {
                        this->report(ErrorKind::invalidName, it->span, "a category needs a name");
                    } else if (std::any_of(this->map.categories.begin(), it, [&](const Category& c) {
                                   return c.name == it->name;
                               })) {
                        this->report(ErrorKind::duplicateName,
                                     it->span,
                                     "category " + quote(it->name) + " is given twice");
                    }
                }
            }

            void variables() {
                for (auto it = this->map.variables.begin(); it != this->map.variables.end(); ++it) {
                    if (!isVariableName(it->name)) {
                        this->report(ErrorKind::invalidName,
                                     it->span,
                                     quote(it->name) + " cannot be a variable's name");
                    } else if (std::any_of(this->map.variables.begin(), it, [&](const Variable& v) {
                                   return v.name == it->name;
                               })) {
                        this->report(ErrorKind::duplicateName,
                                     it->span,
                                     "variable " + quote(it->name) + " is given twice");
                    } else if (this->table.findVariable(it->name)) {
                        this->report(ErrorKind::duplicateName,
                                     it->span,
                                     quote(it->name) + " is the name of a predefined variable");
                    }
                    if (!isVariableType(it->type)) {
                        this->report(ErrorKind::notAVariableType,
                                     it->span,
                                     std::string("variables cannot be of type ") + typeName(it->type) +
                                         " in format version " + std::to_string(formatVersion));
                        continue;
                    }
                    const Info initial = this->expression(it->initial);
                    if (!initial.type) {
                        continue;
                    }
                    if (*initial.type != it->type) {
                        this->report(ErrorKind::typeMismatch,
                                     it->initial.span,
                                     "the initial value of " + quote(it->name) + " must be " + typeName(it->type) +
                                         ", not " + typeName(*initial.type));
                    } else if (initial.constness == Constness::none) {
                        this->report(ErrorKind::notConstant,
                                     it->initial.span,
                                     "the initial value of " + quote(it->name) + " must be a constant");
                    }
                }
            }

            void initials() {
                for (auto it = this->map.predefinedInitials.begin(); it != this->map.predefinedInitials.end(); ++it) {
                    if (!this->table.findVariable(it->variable.name)) {
                        this->report(ErrorKind::unknownVariable,
                                     it->span,
                                     quote(it->variable.name) + " is not a predefined variable");
                        continue;
                    }
                    if (std::any_of(this->map.predefinedInitials.begin(), it, [&](const PredefinedInitial& p) {
                            return p.variable == it->variable;
                        })) {
                        this->report(ErrorKind::duplicateName,
                                     it->span,
                                     "the initial value of " + quote(it->variable.name) +
                                         " with these keys is given twice");
                    }
                    const Info value = this->write(it->variable, it->value, it->span, false, true);
                    if (value.type && value.constness == Constness::none) {
                        this->report(ErrorKind::notConstant, it->value.span, "an initial value must be a constant");
                    }
                }
            }

            void trigger(std::size_t index) {
                const Trigger& trigger = this->map.triggers[index];
                this->currentTrigger = index;
                if (trigger.name.empty()) {
                    this->report(ErrorKind::invalidName, trigger.span, "a trigger needs a name");
                } else if (std::any_of(this->map.triggers.begin(),
                                       this->map.triggers.begin() + static_cast<std::ptrdiff_t>(index),
                                       [&](const Trigger& t) {
                                           return t.name == trigger.name;
                                       })) {
                    this->report(ErrorKind::duplicateName,
                                 trigger.span,
                                 "trigger " + quote(trigger.name) + " is given twice");
                }
                if (!trigger.category.empty() && !this->hasCategory(trigger.category)) {
                    this->report(ErrorKind::unknownCategory, trigger.span, "no category " + quote(trigger.category));
                }

                // The event responses every event gives: the enabled events decide; a trigger whose
                // events are all disabled never runs, then all of its events do.
                const bool anyEnabled = std::any_of(trigger.events.begin(), trigger.events.end(), [](const Event& e) {
                    return e.enabled;
                });
                bool first = true;
                this->provided = Responses::none;
                for (const Event& event: trigger.events) {
                    if (anyEnabled && !event.enabled) {
                        continue;
                    }
                    const Responses gives = this->table[event.call.function].provides;
                    this->provided = first ? gives : (this->provided & gives);
                    first = false;
                }

                for (const Event& event: trigger.events) {
                    this->statementCall(event.call, FunctionKind::event, event.span);
                }
                for (const Condition& condition: trigger.conditions) {
                    const Info info = this->expression(condition.test);
                    if (info.type && *info.type != ValueType::boolean) {
                        this->report(ErrorKind::typeMismatch,
                                     condition.test.span,
                                     std::string("a condition must be boolean, not ") + typeName(*info.type));
                    }
                }
                this->actions(trigger.actions);
                this->currentTrigger.reset();
                this->provided = Responses::none;
            }

            void actions(const std::vector<Action>& actions) {
                for (const Action& action: actions) {
                    if (const auto* node = std::get_if<ActionCall>(&action.node)) {
                        this->statementCall(node->call, FunctionKind::action, action.span);
                    } else if (const auto* node = std::get_if<SetVariable>(&action.node)) {
                        this->write(node->variable, node->value, action.span, true);
                    } else if (const auto* node = std::get_if<IfThenElse>(&action.node)) {
                        const Info info = this->expression(node->condition);
                        if (info.type && *info.type != ValueType::boolean) {
                            this->report(ErrorKind::typeMismatch,
                                         node->condition.span,
                                         std::string("an if condition must be boolean, not ") + typeName(*info.type));
                        }
                        this->actions(node->then);
                        this->actions(node->otherwise);
                    }
                }
            }

            // set Variable = value, or a predefined variable's initial value (constant keys): returns
            // the value's info.
            Info write(const VariableRef& target,
                       const Expression& value,
                       SourceSpan span,
                       bool userAllowed,
                       bool constantKeys = false) {
                std::optional<ValueType> type;
                std::optional<Range> range;
                if (const PredefinedVariableInfo* predefined = this->table.findVariable(target.name)) {
                    this->predefinedKeys(*predefined, target, span, constantKeys);
                    if (!predefined->writable) {
                        this->report(ErrorKind::readOnly, span, quote(target.name) + " is read-only");
                    }
                    type = predefined->type;
                    range = predefined->range;
                } else if (const Variable* user = userAllowed ? this->userVariable(target.name) : nullptr) {
                    if (!target.keys.empty()) {
                        this->report(ErrorKind::wrongKeys,
                                     span,
                                     quote(target.name) + " has no keys (arrays are not in format version " +
                                         std::to_string(formatVersion) + ")");
                    }
                    type = user->type;
                } else {
                    this->report(ErrorKind::unknownVariable, span, "no variable " + quote(target.name));
                }
                const Info info = this->expression(value);
                if (!info.type || !type) {
                    return info;
                }
                if (*info.type != *type) {
                    this->report(ErrorKind::typeMismatch,
                                 value.span,
                                 quote(target.name) + " is " + typeName(*type) + "; the value is " +
                                     typeName(*info.type));
                    return Info{};
                }
                if (range && info.constness == Constness::folded &&
                    (info.value < range->min || info.value > range->max)) {
                    this->report(ErrorKind::outOfRange,
                                 value.span,
                                 quote(target.name) + " takes " + std::to_string(range->min) + ".." +
                                     std::to_string(range->max) + ", not " + std::to_string(info.value));
                }
                return info;
            }

            void predefinedKeys(const PredefinedVariableInfo& predefined,
                                const VariableRef& ref,
                                SourceSpan span,
                                bool constantKeys = false) {
                if (!contains(predefined.games, this->game)) {
                    this->report(ErrorKind::notInGame, span, quote(predefined.name) + " does not exist in this game");
                }
                if (ref.keys.size() != predefined.keys.size()) {
                    this->report(ErrorKind::wrongKeys,
                                 span,
                                 quote(predefined.name) + " takes " + std::to_string(predefined.keys.size()) +
                                     " key(s), not " + std::to_string(ref.keys.size()));
                    return;
                }
                for (std::size_t i = 0; i < ref.keys.size(); ++i) {
                    const Info key = this->expression(ref.keys[i]);
                    if (key.type && *key.type != predefined.keys[i]) {
                        this->report(ErrorKind::wrongKeys,
                                     ref.keys[i].span,
                                     "key " + std::to_string(i + 1) + " of " + quote(predefined.name) + " must be " +
                                         typeName(predefined.keys[i]) + ", not " + typeName(*key.type));
                    } else if (key.type && constantKeys && key.constness == Constness::none) {
                        this->report(ErrorKind::notConstant,
                                     ref.keys[i].span,
                                     "the keys of an initial value must be constants");
                    }
                }
            }

            // A call standing as a line: an event or an action.
            void statementCall(const Call& call, FunctionKind kind, SourceSpan span) {
                const FunctionInfo& function = this->table[call.function];
                if (function.kind != kind) {
                    this->report(ErrorKind::wrongKind,
                                 span,
                                 quote(function.id) + " is " + kindName(function.kind) + ", not " + kindName(kind));
                    return;
                }
                this->arguments(function, call, span);
            }

            // Checks the arguments; returns the weakest constness of them (folded when there are none)
            // and the folded values of the first ones.
            Constness
            arguments(const FunctionInfo& function, const Call& call, SourceSpan span, Folded* values = nullptr) {
                if (!contains(function.games, this->game)) {
                    this->report(ErrorKind::notInGame, span, quote(function.id) + " does not exist in this game");
                }
                if (call.arguments.size() != function.parameters.size()) {
                    this->report(ErrorKind::wrongArgumentCount,
                                 span,
                                 quote(function.id) + " takes " + std::to_string(function.parameters.size()) +
                                     " argument(s), not " + std::to_string(call.arguments.size()));
                    return Constness::none;
                }
                Constness constness = Constness::folded;
                for (std::size_t i = 0; i < call.arguments.size(); ++i) {
                    const Parameter& parameter = function.parameters[i];
                    const Expression& argument = call.arguments[i];
                    const Info info = this->expression(argument, parameter.everyType);
                    if (!info.type) {
                        constness = Constness::none;
                        continue;
                    }
                    constness = weakest(constness, info.constness);
                    if (values && i < values->size()) {
                        (*values)[i] = info.value;
                    }
                    if (*info.type != parameter.type) {
                        this->report(ErrorKind::typeMismatch,
                                     argument.span,
                                     ordinal(i) + " of " + quote(function.id) + " must be " + typeName(parameter.type) +
                                         ", not " + typeName(*info.type));
                        constness = Constness::none;
                        continue;
                    }
                    if (parameter.names != NameKind::none) {
                        this->name(parameter.names, argument);
                    }
                    if (parameter.constantOnly && info.constness == Constness::none) {
                        this->report(ErrorKind::notConstant,
                                     argument.span,
                                     ordinal(i) + " of " + quote(function.id) + " must be a constant");
                    }
                    if (parameter.range && info.constness == Constness::folded &&
                        (info.value < parameter.range->min || info.value > parameter.range->max)) {
                        this->report(ErrorKind::outOfRange,
                                     argument.span,
                                     ordinal(i) + " of " + quote(function.id) + " takes " +
                                         std::to_string(parameter.range->min) + ".." +
                                         std::to_string(parameter.range->max) + ", not " + std::to_string(info.value));
                    }
                }
                return constness;
            }

            // A name argument: a text in quotes that names something that exists.
            void name(NameKind kind, const Expression& argument) {
                const auto* literal = std::get_if<TextLiteral>(&argument.node);
                if (!literal) {
                    this->report(ErrorKind::notConstant, argument.span, "a name must be written in quotes");
                    return;
                }
                const std::string& name = literal->utf8;
                switch (kind) {
                    case NameKind::area:
                        if (name.empty() || !this->names.hasArea(name)) {
                            this->report(ErrorKind::unknownName, argument.span, "no area " + quote(name));
                        }
                        break;
                    case NameKind::unitType:  // "": every type, checked by the parameter it is passed to
                        if (!name.empty() && !this->names.hasUnitType(name)) {
                            this->report(ErrorKind::unknownName, argument.span, "no object type " + quote(name));
                        }
                        break;
                    case NameKind::label:
                        if (name.empty() || !this->names.hasLabel(name)) {
                            this->report(ErrorKind::unknownName, argument.span, "no string label " + quote(name));
                        }
                        break;
                    case NameKind::trigger:
                        if (!this->hasTrigger(name)) {
                            this->report(ErrorKind::unknownName, argument.span, "no trigger " + quote(name));
                        }
                        break;
                    case NameKind::none:
                        break;
                }
            }

            // unit_type(""): a call of a function whose unit type name parameter gets "".
            bool isEveryType(const FunctionInfo& function, const Call& call) const {
                for (std::size_t i = 0; i < function.parameters.size() && i < call.arguments.size(); ++i) {
                    if (function.parameters[i].names != NameKind::unitType) {
                        continue;
                    }
                    const auto* literal = std::get_if<TextLiteral>(&call.arguments[i].node);
                    if (literal && literal->utf8.empty()) {
                        return true;
                    }
                }
                return false;
            }

            Info expression(const Expression& expression, bool everyTypeAllowed = false) {
                return std::visit(
                    [&](const auto& node) {
                        return this->node(node, expression, everyTypeAllowed);
                    },
                    expression.node);
            }

            Info node(const IntegerLiteral& node, const Expression&, bool) {
                return Info{ValueType::integer, Constness::folded, node.value};
            }
            Info node(const BooleanLiteral& node, const Expression&, bool) {
                return Info{ValueType::boolean, Constness::folded, node.value ? 1 : 0};
            }
            Info node(const TextLiteral&, const Expression&, bool) {
                return Info{ValueType::text, Constness::constant};
            }
            Info node(const VariableRef& node, const Expression& expression, bool) {
                if (const PredefinedVariableInfo* predefined = this->table.findVariable(node.name)) {
                    this->predefinedKeys(*predefined, node, expression.span);
                    return Info{predefined->type};
                }
                const Variable* user = this->userVariable(node.name);
                if (!user) {
                    this->report(ErrorKind::unknownVariable, expression.span, "no variable " + quote(node.name));
                    return Info{};
                }
                if (!node.keys.empty()) {
                    this->report(ErrorKind::wrongKeys,
                                 expression.span,
                                 quote(node.name) + " has no keys (arrays are not in format version " +
                                     std::to_string(formatVersion) + ")");
                }
                return Info{user->type};
            }
            Info node(const Call& node, const Expression& expression, bool everyTypeAllowed) {
                const FunctionInfo& function = this->table[node.function];
                if (function.kind != FunctionKind::call) {
                    this->report(ErrorKind::wrongKind,
                                 expression.span,
                                 quote(function.id) + " is " + kindName(function.kind) + ", not a value");
                    return Info{};
                }
                if ((this->provided & function.needs) != function.needs) {
                    this->report(ErrorKind::missingEventResponse,
                                 expression.span,
                                 quote(function.id) +
                                     " needs an event that gives it; not every event of this trigger does");
                }
                Folded values{};
                const Constness arguments = this->arguments(function, node, expression.span, &values);
                if (!everyTypeAllowed && this->isEveryType(function, node)) {
                    this->report(ErrorKind::everyTypeNotAllowed,
                                 expression.span,
                                 this->text(expression) +
                                     " (every type) is allowed only where a parameter takes every type");
                }
                Info result{function.returns};
                if (!function.constant) {
                    return result;
                }
                result.constness =
                    function.builtin == Builtin::none ? weakest(arguments, Constness::constant) : arguments;
                if (result.constness == Constness::folded) {
                    result.value = fold(function.builtin, values);
                }
                return result;
            }
            // A builtin of folded integer arguments.
            static std::int32_t fold(Builtin builtin, const Folded& values) {
                switch (builtin) {
                    case Builtin::min:
                        return std::min(values[0], values[1]);
                    case Builtin::max:
                        return std::max(values[0], values[1]);
                    case Builtin::clamp:
                        return std::min(std::max(values[0], values[1]), values[2]);
                    case Builtin::none:
                        break;
                }
                return 0;
            }
            Info node(const Unary& node, const Expression& expression, bool) {
                const Info operand = this->expression(*node.operand);
                if (!operand.type) {
                    return Info{};
                }
                const ValueType wanted = node.op == UnaryOp::neg ? ValueType::integer : ValueType::boolean;
                if (*operand.type != wanted) {
                    this->report(ErrorKind::typeMismatch,
                                 expression.span,
                                 std::string("'") + operatorText(node.op) + "' needs " + typeName(wanted) + ", not " +
                                     typeName(*operand.type));
                    return Info{};
                }
                Info result{wanted, operand.constness};
                if (operand.constness != Constness::folded) {
                    return result;
                }
                if (node.op == UnaryOp::not_) {
                    result.value = operand.value ? 0 : 1;
                    return result;
                }
                const ArithmeticResult negated = negate(operand.value);
                if (negated.error) {
                    this->report(ErrorKind::overflow,
                                 expression.span,
                                 std::string(errorText(*negated.error)) + " in " + this->text(expression));
                    result.constness = Constness::none;
                    return result;
                }
                result.value = negated.value;
                return result;
            }
            Info node(const Binary& node, const Expression& expression, bool) {
                const Info left = this->expression(*node.left);
                const Info right = this->expression(*node.right);
                if (!left.type || !right.type) {
                    return Info{};
                }
                const auto mismatch = [&](const char* needs) {
                    this->report(ErrorKind::typeMismatch,
                                 expression.span,
                                 std::string("'") + operatorText(node.op) + "' needs " + needs + ", not " +
                                     typeName(*left.type) + " and " + typeName(*right.type));
                    return Info{};
                };
                Info result;
                result.constness = weakest(left.constness, right.constness);
                if (isArithmetic(node.op)) {
                    if (*left.type != ValueType::integer || *right.type != ValueType::integer) {
                        return mismatch("integers");
                    }
                    result.type = ValueType::integer;
                    const bool divides = node.op == BinaryOp::div || node.op == BinaryOp::mod;
                    if (divides && right.constness == Constness::folded && right.value == 0) {
                        this->report(ErrorKind::divisionByZero,
                                     expression.span,
                                     std::string(errorText(ArithmeticError::divisionByZero)) + " in " +
                                         this->text(expression));
                        result.constness = Constness::none;
                        return result;
                    }
                    if (result.constness == Constness::folded) {
                        const ArithmeticResult computed = arithmetic(node.op, left.value, right.value);
                        if (computed.error) {
                            this->report(*computed.error == ArithmeticError::overflow ? ErrorKind::overflow
                                                                                      : ErrorKind::divisionByZero,
                                         expression.span,
                                         std::string(errorText(*computed.error)) + " in " + this->text(expression));
                            result.constness = Constness::none;
                            return result;
                        }
                        result.value = computed.value;
                    }
                    return result;
                }
                if (isLogical(node.op)) {
                    if (*left.type != ValueType::boolean || *right.type != ValueType::boolean) {
                        return mismatch("booleans");
                    }
                    result.type = ValueType::boolean;
                    if (result.constness == Constness::folded) {
                        result.value =
                            node.op == BinaryOp::and_ ? (left.value && right.value) : (left.value || right.value);
                    }
                    return result;
                }
                // Comparisons: == and != on two values of one type (text excepted: it is never
                // compared in logic, 9.4), < <= > >= on integers.
                const bool equality = node.op == BinaryOp::eq || node.op == BinaryOp::ne;
                if (equality ? (*left.type != *right.type || *left.type == ValueType::text)
                             : (*left.type != ValueType::integer || *right.type != ValueType::integer)) {
                    return mismatch(equality ? "two values of one type (not text)" : "integers");
                }
                result.type = ValueType::boolean;
                if (result.constness == Constness::folded) {
                    const std::int32_t a = left.value, b = right.value;
                    switch (node.op) {
                        case BinaryOp::eq:
                            result.value = a == b;
                            break;
                        case BinaryOp::ne:
                            result.value = a != b;
                            break;
                        case BinaryOp::lt:
                            result.value = a < b;
                            break;
                        case BinaryOp::le:
                            result.value = a <= b;
                            break;
                        case BinaryOp::gt:
                            result.value = a > b;
                            break;
                        default:
                            result.value = a >= b;
                            break;
                    }
                }
                return result;
            }
        };

        const MapNames Checker::defaultNames{};
    }

    std::vector<Error> check(const TriggerMap& map, const CheckOptions& options) {
        return Checker(map, options).run();
    }
}
