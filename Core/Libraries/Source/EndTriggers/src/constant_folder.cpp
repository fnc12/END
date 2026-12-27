#include "constant_folder.h"

#include <vector>

namespace etg {

    ConstantFolder::ConstantFolder(const FunctionTable& functionTable) : functionTable(functionTable) {}

    std::optional<std::int32_t> ConstantFolder::fold(const Expression& expression) const {
        return std::visit(
            [this](const auto& node) {
                return this->foldNode(node);
            },
            expression.node);
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const IntegerLiteral& integerLiteral) const {
        return integerLiteral.value;
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const FixedLiteral&) const {
        return std::nullopt;
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const BooleanLiteral& booleanLiteral) const {
        if (booleanLiteral.value) {
            return 1;
        }
        return 0;
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const TextLiteral&) const {
        return std::nullopt;
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const VariableReference&) const {
        return std::nullopt;
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const Call& call) const {
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        if (!isFoldable(functionEntry.builtin) || functionEntry.builtin == Builtin::fixedOfInteger) {
            return std::nullopt;
        }
        std::vector<std::int32_t> values;
        values.reserve(call.arguments.size());
        for (const Spanned<Expression>& argument: call.arguments) {
            const std::optional<std::int32_t> value = this->fold(argument.node);
            if (!value) {
                return std::nullopt;
            }
            values.push_back(*value);
        }
        if (functionEntry.builtin == Builtin::minimum) {
            return this->arithmetic.minimum(values.at(0), values.at(1));
        }
        if (functionEntry.builtin == Builtin::maximum) {
            return this->arithmetic.maximum(values.at(0), values.at(1));
        }
        if (functionEntry.builtin == Builtin::noObject) {
            return noObjectValue;
        }
        if (functionEntry.builtin == Builtin::noPosition) {
            return noPositionValue;
        }
        return this->arithmetic.clamp(values.at(0), values.at(1), values.at(2));
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const UnaryOperation& unaryOperation) const {
        const std::optional<std::int32_t> value = this->fold(unaryOperation.expression->node);
        if (!value) {
            return std::nullopt;
        }
        if (unaryOperation.unaryOperator == UnaryOperator::logicalNot) {
            if (*value == 0) {
                return 1;
            }
            return 0;
        }
        const ArithmeticResult arithmeticResult = this->arithmetic.negate(*value);
        if (arithmeticResult.arithmeticError) {
            return std::nullopt;
        }
        return arithmeticResult.value;
    }

    std::optional<std::int32_t> ConstantFolder::foldNode(const BinaryOperation& binaryOperation) const {
        const std::optional<std::int32_t> leftValue = this->fold(binaryOperation.leftExpression->node);
        const std::optional<std::int32_t> rightValue = this->fold(binaryOperation.rightExpression->node);
        if (!leftValue || !rightValue) {
            return std::nullopt;
        }
        const BinaryOperator binaryOperator = binaryOperation.binaryOperator;
        if (isArithmetic(binaryOperator)) {
            const ArithmeticResult arithmeticResult = this->arithmetic.apply(binaryOperator, *leftValue, *rightValue);
            if (arithmeticResult.arithmeticError) {
                return std::nullopt;
            }
            return arithmeticResult.value;
        }
        bool result = false;
        switch (binaryOperator) {
            case BinaryOperator::equal:
                result = *leftValue == *rightValue;
                break;
            case BinaryOperator::notEqual:
                result = *leftValue != *rightValue;
                break;
            case BinaryOperator::less:
                result = *leftValue < *rightValue;
                break;
            case BinaryOperator::lessOrEqual:
                result = *leftValue <= *rightValue;
                break;
            case BinaryOperator::greater:
                result = *leftValue > *rightValue;
                break;
            case BinaryOperator::greaterOrEqual:
                result = *leftValue >= *rightValue;
                break;
            case BinaryOperator::logicalAnd:
                result = *leftValue != 0 && *rightValue != 0;
                break;
            case BinaryOperator::logicalOr:
                result = *leftValue != 0 || *rightValue != 0;
                break;
            default:
                break;
        }
        if (result) {
            return 1;
        }
        return 0;
    }
}
