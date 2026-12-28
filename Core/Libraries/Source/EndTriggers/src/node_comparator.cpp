#include "end_triggers/node_comparator.h"

namespace etg {

    bool NodeComparator::compare(const IntegerLiteral& leftIntegerLiteral,
                                 const IntegerLiteral& rightIntegerLiteral) const {
        return leftIntegerLiteral == rightIntegerLiteral;
    }

    bool NodeComparator::compare(const FixedLiteral& leftFixedLiteral, const FixedLiteral& rightFixedLiteral) const {
        return leftFixedLiteral == rightFixedLiteral;
    }

    bool NodeComparator::compare(const BooleanLiteral& leftBooleanLiteral,
                                 const BooleanLiteral& rightBooleanLiteral) const {
        return leftBooleanLiteral == rightBooleanLiteral;
    }

    bool NodeComparator::compare(const TextLiteral& leftTextLiteral, const TextLiteral& rightTextLiteral) const {
        return leftTextLiteral == rightTextLiteral;
    }

    bool NodeComparator::compare(const VariableReference& leftVariableReference,
                                 const VariableReference& rightVariableReference) const {
        return leftVariableReference.name == rightVariableReference.name &&
               this->compare(leftVariableReference.keys, rightVariableReference.keys);
    }

    bool NodeComparator::compare(const Call& leftCall, const Call& rightCall) const {
        return leftCall.functionId == rightCall.functionId && this->compare(leftCall.arguments, rightCall.arguments);
    }

    bool NodeComparator::compare(const UnaryOperation& leftUnaryOperation,
                                 const UnaryOperation& rightUnaryOperation) const {
        return leftUnaryOperation.unaryOperator == rightUnaryOperation.unaryOperator &&
               this->compare(leftUnaryOperation.expression, rightUnaryOperation.expression);
    }

    bool NodeComparator::compare(const BinaryOperation& leftBinaryOperation,
                                 const BinaryOperation& rightBinaryOperation) const {
        return leftBinaryOperation.binaryOperator == rightBinaryOperation.binaryOperator &&
               this->compare(leftBinaryOperation.leftExpression, rightBinaryOperation.leftExpression) &&
               this->compare(leftBinaryOperation.rightExpression, rightBinaryOperation.rightExpression);
    }

    bool NodeComparator::compare(const Expression& leftExpression, const Expression& rightExpression) const {
        return this->compare(leftExpression.node, rightExpression.node);
    }

    bool NodeComparator::compare(const Comment& leftComment, const Comment& rightComment) const {
        return leftComment == rightComment;
    }

    bool NodeComparator::compare(const SetVariable& leftSetVariable, const SetVariable& rightSetVariable) const {
        return this->compare(leftSetVariable.variableReference, rightSetVariable.variableReference) &&
               this->compare(leftSetVariable.expression, rightSetVariable.expression);
    }

    bool NodeComparator::compare(const IfThenElse& leftIfThenElse, const IfThenElse& rightIfThenElse) const {
        return this->compare(leftIfThenElse.conditionExpression, rightIfThenElse.conditionExpression) &&
               this->compare(leftIfThenElse.thenActions, rightIfThenElse.thenActions) &&
               this->compare(leftIfThenElse.elseActions, rightIfThenElse.elseActions);
    }

    bool NodeComparator::compare(const Action& leftAction, const Action& rightAction) const {
        return this->compare(leftAction.node, rightAction.node);
    }

    bool NodeComparator::compare(const Event& leftEvent, const Event& rightEvent) const {
        return this->compare(leftEvent.call, rightEvent.call);
    }

    bool NodeComparator::compare(const Condition& leftCondition, const Condition& rightCondition) const {
        return this->compare(leftCondition.expression, rightCondition.expression);
    }

    bool NodeComparator::compare(const Trigger& leftTrigger, const Trigger& rightTrigger) const {
        return leftTrigger.name == rightTrigger.name && leftTrigger.categoryName == rightTrigger.categoryName &&
               leftTrigger.enabled == rightTrigger.enabled && leftTrigger.initiallyOn == rightTrigger.initiallyOn &&
               this->compare(leftTrigger.comments, rightTrigger.comments) &&
               this->compare(leftTrigger.events, rightTrigger.events) &&
               this->compare(leftTrigger.conditions, rightTrigger.conditions) &&
               this->compare(leftTrigger.actions, rightTrigger.actions);
    }

    bool NodeComparator::compare(const Category& leftCategory, const Category& rightCategory) const {
        return leftCategory == rightCategory;
    }

    bool NodeComparator::compare(const Variable& leftVariable, const Variable& rightVariable) const {
        return leftVariable.name == rightVariable.name && leftVariable.valueType == rightVariable.valueType &&
               this->compare(leftVariable.initialExpression, rightVariable.initialExpression);
    }

    bool NodeComparator::compare(const PredefinedInitialValue& leftPredefinedInitialValue,
                                 const PredefinedInitialValue& rightPredefinedInitialValue) const {
        return this->compare(leftPredefinedInitialValue.variableReference,
                             rightPredefinedInitialValue.variableReference) &&
               this->compare(leftPredefinedInitialValue.expression, rightPredefinedInitialValue.expression);
    }

    bool NodeComparator::compare(const TriggerMap& leftTriggerMap, const TriggerMap& rightTriggerMap) const {
        return leftTriggerMap.formatVersion == rightTriggerMap.formatVersion &&
               this->compare(leftTriggerMap.categories, rightTriggerMap.categories) &&
               this->compare(leftTriggerMap.variables, rightTriggerMap.variables) &&
               this->compare(leftTriggerMap.predefinedInitialValues, rightTriggerMap.predefinedInitialValues) &&
               this->compare(leftTriggerMap.triggers, rightTriggerMap.triggers);
    }
}
