#include "end_triggers/errors.h"
#include "end_triggers/model.h"

#include <array>
#include <utility>

namespace etg {

    namespace {
        // A recursive operand: both missing, or both present and equal.
        bool sameOperand(const std::unique_ptr<Expression>& a, const std::unique_ptr<Expression>& b) {
            if (!a || !b) {
                return !a && !b;
            }
            return *a == *b;
        }

        constexpr std::array<const char*, 8>
            typeNames{"integer", "boolean", "player", "unit", "unit_type", "area", "text", "trigger"};
        constexpr std::array<const char*, 16>
            binaryTexts{"+", "-", "*", "&+", "&-", "&*", "/", "%", "==", "!=", "<", "<=", ">", ">=", "and", "or"};
    }

    bool VariableRef::operator==(const VariableRef& other) const {
        return this->name == other.name && this->keys == other.keys;
    }
    bool Call::operator==(const Call& other) const {
        return this->function == other.function && this->arguments == other.arguments;
    }
    bool Unary::operator==(const Unary& other) const {
        return this->op == other.op && sameOperand(this->operand, other.operand);
    }
    bool Binary::operator==(const Binary& other) const {
        return this->op == other.op && sameOperand(this->left, other.left) && sameOperand(this->right, other.right);
    }
    bool IfThenElse::operator==(const IfThenElse& other) const {
        return this->condition == other.condition && this->then == other.then && this->otherwise == other.otherwise;
    }

    Expression integer(std::int32_t value) {
        return Expression{IntegerLiteral{value}, {}};
    }
    Expression boolean(bool value) {
        return Expression{BooleanLiteral{value}, {}};
    }
    Expression text(std::string utf8) {
        return Expression{TextLiteral{std::move(utf8)}, {}};
    }
    Expression variable(std::string name, std::vector<Expression> keys) {
        return Expression{VariableRef{std::move(name), std::move(keys)}, {}};
    }
    Expression call(FunctionId function, std::vector<Expression> arguments) {
        return Expression{Call{function, std::move(arguments)}, {}};
    }
    Expression unary(UnaryOp op, Expression operand) {
        return Expression{Unary{op, std::make_unique<Expression>(std::move(operand))}, {}};
    }
    Expression binary(BinaryOp op, Expression left, Expression right) {
        return Expression{
            Binary{op, std::make_unique<Expression>(std::move(left)), std::make_unique<Expression>(std::move(right))},
            {}};
    }

    const char* typeName(ValueType type) {
        return typeNames[static_cast<std::size_t>(type)];
    }
    std::optional<ValueType> typeFromName(std::string_view name) {
        for (std::size_t i = 0; i < typeNames.size(); ++i) {
            if (name == typeNames[i]) {
                return static_cast<ValueType>(i);
            }
        }
        return std::nullopt;
    }
    const char* operatorText(BinaryOp op) {
        return binaryTexts[static_cast<std::size_t>(op)];
    }
    const char* operatorText(UnaryOp op) {
        return op == UnaryOp::neg ? "-" : "not";
    }

    std::string Error::describe() const {
        std::string out = std::to_string(this->span.line);
        out += ':';
        out += std::to_string(this->span.column);
        out += ": ";
        out += this->message;
        return out;
    }
}
