#pragma once

// Helpers for building expressions in code (the editor's commands, tests).

#include "expression.h"

#include <cstdint>
#include <string>
#include <vector>

namespace etg {

    Expression integerLiteral(std::int32_t value);

    Expression booleanLiteral(bool value);

    Expression textLiteral(std::string utf8);

    Expression variableReference(std::string name, std::vector<Expression> keys = {});

    Expression call(FunctionId functionId, std::vector<Expression> arguments = {});

    Expression unaryOperation(UnaryOperator unaryOperator, Expression expression);

    Expression binaryOperation(BinaryOperator binaryOperator, Expression leftExpression, Expression rightExpression);
}
