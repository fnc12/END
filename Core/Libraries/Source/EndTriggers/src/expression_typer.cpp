/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "end_triggers/expression_typer.h"

#include <variant>

namespace etg {

    ExpressionTyper::ExpressionTyper(const TriggerMap& triggerMap, const FunctionTable& functionTable) :
        triggerMap(triggerMap), functionTable(functionTable) {}

    std::optional<ValueType> ExpressionTyper::typeOf(const Expression& expression) const {
        return std::visit(
            [this](const auto& node) {
                return this->typeOfNode(node);
            },
            expression.node);
    }

    std::optional<ValueType> ExpressionTyper::typeOf(const VariableReference& variableReference) const {
        if (const PredefinedVariableEntry* predefined =
                this->functionTable.findPredefinedVariable(variableReference.name)) {
            return predefined->valueType;
        }
        for (const std::variant<Spanned<Variable>, Spanned<Comment>>& entry: this->triggerMap.variables) {
            const Spanned<Variable>* variable = std::get_if<Spanned<Variable>>(&entry);
            if (variable && variable->node.name == variableReference.name) {
                return variable->node.valueType;
            }
        }
        return std::nullopt;
    }

    std::optional<ValueType> ExpressionTyper::typeOfNode(const IntegerLiteral&) const {
        return ValueType::integer;
    }

    std::optional<ValueType> ExpressionTyper::typeOfNode(const FixedLiteral&) const {
        return ValueType::fixed;
    }

    std::optional<ValueType> ExpressionTyper::typeOfNode(const BooleanLiteral&) const {
        return ValueType::boolean;
    }

    std::optional<ValueType> ExpressionTyper::typeOfNode(const TextLiteral&) const {
        return ValueType::text;
    }

    std::optional<ValueType> ExpressionTyper::typeOfNode(const VariableReference& variableReference) const {
        return this->typeOf(variableReference);
    }

    std::optional<ValueType> ExpressionTyper::typeOfNode(const Call& call) const {
        if (call.functionId >= this->functionTable.functions().size()) {
            return std::nullopt;
        }
        return this->functionTable.at(call.functionId).returnValueType;
    }

    // not is boolean; - has its operand's type (integer or fixed).
    std::optional<ValueType> ExpressionTyper::typeOfNode(const UnaryOperation& unaryOperation) const {
        if (unaryOperation.unaryOperator == UnaryOperator::logicalNot) {
            return ValueType::boolean;
        }
        if (unaryOperation.expression && this->typeOf(unaryOperation.expression->node) == ValueType::fixed) {
            return ValueType::fixed;
        }
        return ValueType::integer;
    }

    // Comparisons and and/or are boolean; arithmetic is fixed when either operand is (the other then is a fixed
    // number too, or an integer literal read as one), else integer.
    std::optional<ValueType> ExpressionTyper::typeOfNode(const BinaryOperation& binaryOperation) const {
        if (!isArithmetic(binaryOperation.binaryOperator)) {
            return ValueType::boolean;
        }
        const bool fixedLeft = binaryOperation.leftExpression &&
                               this->typeOf(binaryOperation.leftExpression->node) == ValueType::fixed;
        const bool fixedRight = binaryOperation.rightExpression &&
                                this->typeOf(binaryOperation.rightExpression->node) == ValueType::fixed;
        if (fixedLeft || fixedRight) {
            return ValueType::fixed;
        }
        return ValueType::integer;
    }
}
