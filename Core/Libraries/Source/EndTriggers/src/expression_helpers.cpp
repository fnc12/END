#include "end_triggers/expression_helpers.h"

#include <memory>
#include <utility>

namespace etg {

    namespace {
        // A child built in code: it was written nowhere, so its span is empty.
        std::unique_ptr<Spanned<Expression>> operand(Expression expression) {
            return std::make_unique<Spanned<Expression>>(Spanned<Expression>{{}, std::move(expression)});
        }

        std::vector<Spanned<Expression>> unplaced(std::vector<Expression> expressions) {
            std::vector<Spanned<Expression>> result;
            result.reserve(expressions.size());
            for (Expression& expression: expressions) {
                result.push_back(Spanned<Expression>{{}, std::move(expression)});
            }
            return result;
        }
    }

    Expression integerLiteral(std::int32_t value) {
        return Expression{IntegerLiteral{value}};
    }

    Expression fixedLiteral(std::int32_t value) {
        return Expression{FixedLiteral{value}};
    }

    Expression booleanLiteral(bool value) {
        return Expression{BooleanLiteral{value}};
    }

    Expression textLiteral(std::string utf8) {
        return Expression{TextLiteral{std::move(utf8)}};
    }

    Expression variableReference(std::string name, std::vector<Expression> keys) {
        return Expression{VariableReference{std::move(name), unplaced(std::move(keys))}};
    }

    Expression call(FunctionId functionId, std::vector<Expression> arguments) {
        return Expression{Call{functionId, unplaced(std::move(arguments))}};
    }

    Expression unaryOperation(UnaryOperator unaryOperator, Expression expression) {
        return Expression{UnaryOperation{unaryOperator, operand(std::move(expression))}};
    }

    Expression binaryOperation(BinaryOperator binaryOperator, Expression leftExpression, Expression rightExpression) {
        return Expression{
            BinaryOperation{binaryOperator, operand(std::move(leftExpression)), operand(std::move(rightExpression))}};
    }
}
