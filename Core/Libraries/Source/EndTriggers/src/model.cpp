// The comparisons of the nodes that hold their recursion: written out because an operand behind a
// std::unique_ptr is compared by value, not by address. They compare everything, the positions of
// the Spanned children included (node_comparator.h leaves those out).

#include "end_triggers/action.h"
#include "end_triggers/expression.h"
#include "end_triggers/if_then_else.h"

#include <memory>

namespace etg {

    namespace {
        // Both missing, or both present and equal.
        bool sameOperand(const std::unique_ptr<Spanned<Expression>>& leftExpression,
                         const std::unique_ptr<Spanned<Expression>>& rightExpression) {
            if (!leftExpression || !rightExpression) {
                return !leftExpression && !rightExpression;
            }
            return *leftExpression == *rightExpression;
        }
    }

    bool VariableReference::operator==(const VariableReference& variableReference) const {
        return this->name == variableReference.name && this->keys == variableReference.keys;
    }

    bool Call::operator==(const Call& call) const {
        return this->functionId == call.functionId && this->arguments == call.arguments;
    }

    bool UnaryOperation::operator==(const UnaryOperation& unaryOperation) const {
        return this->unaryOperator == unaryOperation.unaryOperator &&
               sameOperand(this->expression, unaryOperation.expression);
    }

    bool BinaryOperation::operator==(const BinaryOperation& binaryOperation) const {
        return this->binaryOperator == binaryOperation.binaryOperator &&
               sameOperand(this->leftExpression, binaryOperation.leftExpression) &&
               sameOperand(this->rightExpression, binaryOperation.rightExpression);
    }

    bool IfThenElse::operator==(const IfThenElse& ifThenElse) const {
        return this->conditionExpression == ifThenElse.conditionExpression &&
               this->thenActions == ifThenElse.thenActions && this->elseActions == ifThenElse.elseActions;
    }
}
