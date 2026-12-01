#pragma once

// The END trigger document (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md, 5.2): what a map's
// triggers say, as a tree of typed values. It is passive: no runtime state lives here (that is the
// process, a later phase). Closed sets are std::variant of typed structs; the only std::unique_ptr
// are the recursive operands of Unary and Binary, the other recursion goes through containers.
// Names, not pointers, inside the tree (variables, triggers, areas, object types); function names
// are resolved to a FunctionId once, by the parser.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace etg {

    // The value types of the trigger language. Text form: integer, boolean, player, unit,
    // unit_type, area, text, trigger.
    enum class ValueType : std::uint8_t { integer, boolean, player, unit, unitType, area, text, trigger };

    enum class BinaryOp : std::uint8_t {
        add,
        sub,
        mul,  // + - *: trap on overflow
        wrappingAdd,
        wrappingSub,
        wrappingMul,  // &+ &- &*: wrap
        div,
        mod,  // / %: zero and INT32_MIN / -1 are errors
        eq,
        ne,
        lt,
        le,
        gt,
        ge,
        and_,
        or_,
    };
    enum class UnaryOp : std::uint8_t { neg, not_ };

    // An index into the function table (function_table.h); the text form stores the function's id.
    using FunctionId = std::uint16_t;

    // Where a node came from in the parsed text: 1-based line and byte column, the length in bytes
    // on that line. 0 when the node was not parsed. Positions are not content: any two spans
    // compare equal, so two trees are equal when what they say is equal, wherever it was written.
    struct SourceSpan {
        std::uint32_t line = 0;
        std::uint32_t column = 0;
        std::uint32_t length = 0;

        friend bool operator==(const SourceSpan&, const SourceSpan&) {
            return true;
        }
    };

    struct Expression;

    struct IntegerLiteral {
        std::int32_t value = 0;
        bool operator==(const IntegerLiteral&) const = default;
    };
    struct BooleanLiteral {
        bool value = false;
        bool operator==(const BooleanLiteral&) const = default;
    };
    struct TextLiteral {  // UTF-8: plain text, or a name (an area, an object type, a string label)
        std::string utf8;
        bool operator==(const TextLiteral&) const = default;
    };
    // A user variable (no keys) or a predefined variable with its keys (DepositAmount[type]).
    struct VariableRef {
        std::string name;
        std::vector<Expression> keys;
        bool operator==(const VariableRef&) const;
    };
    struct Call {
        FunctionId function = 0;
        std::vector<Expression> arguments;
        bool operator==(const Call&) const;
    };
    struct Unary {
        UnaryOp op = UnaryOp::neg;
        std::unique_ptr<Expression> operand;
        bool operator==(const Unary&) const;
    };
    struct Binary {
        BinaryOp op = BinaryOp::add;
        std::unique_ptr<Expression> left, right;
        bool operator==(const Binary&) const;
    };

    struct Expression {
        std::variant<IntegerLiteral, BooleanLiteral, TextLiteral, VariableRef, Call, Unary, Binary> node;
        SourceSpan span;
        bool operator==(const Expression&) const = default;
    };

    struct Action;
    struct ActionCall {
        Call call;
        bool operator==(const ActionCall&) const = default;
    };
    struct SetVariable {
        VariableRef variable;
        Expression value;
        bool operator==(const SetVariable&) const = default;
    };
    struct IfThenElse {
        Expression condition;
        std::vector<Action> then, otherwise;
        bool operator==(const IfThenElse&) const;
    };
    struct Comment {  // one line, no line break
        std::string text;
        bool operator==(const Comment&) const = default;
    };
    struct Action {
        std::variant<ActionCall, SetVariable, IfThenElse, Comment> node;
        bool enabled = true;
        SourceSpan span;
        bool operator==(const Action&) const = default;
    };

    struct Event {
        Call call;
        bool enabled = true;
        SourceSpan span;
        bool operator==(const Event&) const = default;
    };
    // A boolean expression; a trigger's conditions are AND-ed.
    struct Condition {
        Expression test;
        bool enabled = true;
        bool operator==(const Condition&) const = default;
    };

    struct Trigger {
        std::string name;
        std::string category;  // "": none
        std::string comment;  // its lines joined with '\n'
        bool enabled = true;  // WC3 "Enabled": compiled at all
        bool initiallyOn = true;  // WC3 "Initially On": the process starts with it on
        std::vector<Event> events;
        std::vector<Condition> conditions;
        std::vector<Action> actions;
        SourceSpan span;
        bool operator==(const Trigger&) const = default;
    };
    struct Variable {
        std::string name;
        ValueType type = ValueType::integer;
        Expression initial;  // a constant
        SourceSpan span;
        bool operator==(const Variable&) const = default;
    };
    // A predefined variable's start value at map load (8.5): initial DepositAmount[...] = 150.
    struct PredefinedInitial {
        VariableRef variable;
        Expression value;
        SourceSpan span;
        bool operator==(const PredefinedInitial&) const = default;
    };
    struct Category {
        std::string name;
        SourceSpan span;
        bool operator==(const Category&) const = default;
    };

    // The format version this library reads and writes.
    inline constexpr std::uint32_t formatVersion = 1;

    struct TriggerMap {
        std::uint32_t formatVersion = etg::formatVersion;
        std::vector<Category> categories;
        std::vector<Variable> variables;
        std::vector<PredefinedInitial> predefinedInitials;
        std::vector<Trigger> triggers;
        bool operator==(const TriggerMap&) const = default;
    };

    // Helpers for building trees in code (the editor's commands, tests).
    Expression integer(std::int32_t value);
    Expression boolean(bool value);
    Expression text(std::string utf8);
    Expression variable(std::string name, std::vector<Expression> keys = {});
    Expression call(FunctionId function, std::vector<Expression> arguments = {});
    Expression unary(UnaryOp op, Expression operand);
    Expression binary(BinaryOp op, Expression left, Expression right);

    // The text form's name of a type and the reverse ("unit_type" <-> ValueType::unitType).
    const char* typeName(ValueType type);
    std::optional<ValueType> typeFromName(std::string_view name);
    // The operator as written: "+", "&+", "==", "and", "not", ...
    const char* operatorText(BinaryOp op);
    const char* operatorText(UnaryOp op);
}
