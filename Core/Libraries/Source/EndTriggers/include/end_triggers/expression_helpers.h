#pragma once

// Helpers for building expressions in code (the editor's commands, tests). A node built in code
// was written nowhere: the Spanned children they make have empty spans.

#include "expression.h"

#include <cstdint>
#include <string>
#include <vector>

namespace etg {

    Expression integerLiteral(std::int32_t value);

    // A decimal literal of that Q16.16 value (fixed_point.h): fixedLiteral(98304) is 1.5.
    Expression fixedLiteral(std::int32_t value);

    Expression booleanLiteral(bool value);

    Expression textLiteral(std::string utf8);

    Expression variableReference(std::string name, std::vector<Expression> keys = {});

    Expression call(FunctionId functionId, std::vector<Expression> arguments = {});

    Expression unaryOperation(UnaryOperator unaryOperator, Expression expression);

    Expression binaryOperation(BinaryOperator binaryOperator, Expression leftExpression, Expression rightExpression);
}
