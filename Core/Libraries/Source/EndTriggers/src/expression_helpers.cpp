#include "end_triggers/expression_helpers.h"

#include <memory>
#include <utility>

namespace etg {

    Expression integerLiteral(std::int32_t value) {
        return Expression{IntegerLiteral{value}};
    }

    Expression booleanLiteral(bool value) {
        return Expression{BooleanLiteral{value}};
    }

    Expression textLiteral(std::string utf8) {
        return Expression{TextLiteral{std::move(utf8)}};
    }

    Expression variableReference(std::string name, std::vector<Expression> keys) {
        return Expression{VariableReference{std::move(name), std::move(keys)}};
    }

    Expression call(FunctionId functionId, std::vector<Expression> arguments) {
        return Expression{Call{functionId, std::move(arguments)}};
    }

    Expression unaryOperation(UnaryOperator unaryOperator, Expression expression) {
        return Expression{UnaryOperation{unaryOperator, std::make_unique<Expression>(std::move(expression))}};
    }

    Expression binaryOperation(BinaryOperator binaryOperator, Expression leftExpression, Expression rightExpression) {
        return Expression{BinaryOperation{binaryOperator,
                                          std::make_unique<Expression>(std::move(leftExpression)),
                                          std::make_unique<Expression>(std::move(rightExpression))}};
    }
}
