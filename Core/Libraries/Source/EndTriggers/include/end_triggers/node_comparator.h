#pragma once

#include "trigger_map.h"

#include <algorithm>
#include <memory>
#include <type_traits>
#include <variant>
#include <vector>

namespace etg {

    // Whether two trees say the same, wherever they were written: like ==, but every Spanned on
    // the way down is compared by its node alone. A Spanned, a list, a variant and an operand
    // pointer are compared by the templates, each kind of node by its own overload, which walks
    // its children with compare again. A kind of node without an overload does not compile, so no
    // position is compared by accident.
    class NodeComparator {
      public:
        template<class T>
        bool compare(const Spanned<T>& leftSpanned, const Spanned<T>& rightSpanned) const {
            return this->compare(leftSpanned.node, rightSpanned.node);
        }

        template<class T>
        bool compare(const std::vector<T>& leftEntries, const std::vector<T>& rightEntries) const {
            return std::equal(leftEntries.begin(),
                              leftEntries.end(),
                              rightEntries.begin(),
                              rightEntries.end(),
                              [this](const T& leftEntry, const T& rightEntry) {
                                  return this->compare(leftEntry, rightEntry);
                              });
        }

        template<class... Alternatives>
        bool compare(const std::variant<Alternatives...>& leftVariant,
                     const std::variant<Alternatives...>& rightVariant) const {
            if (leftVariant.index() != rightVariant.index()) {
                return false;
            }
            return std::visit(
                [this, &rightVariant](const auto& leftAlternative) {
                    using Alternative = std::decay_t<decltype(leftAlternative)>;
                    return this->compare(leftAlternative, std::get<Alternative>(rightVariant));
                },
                leftVariant);
        }

        // Both missing, or both present and the same.
        template<class T>
        bool compare(const std::unique_ptr<T>& leftPointer, const std::unique_ptr<T>& rightPointer) const {
            if (!leftPointer || !rightPointer) {
                return !leftPointer && !rightPointer;
            }
            return this->compare(*leftPointer, *rightPointer);
        }

        bool compare(const IntegerLiteral& leftIntegerLiteral, const IntegerLiteral& rightIntegerLiteral) const;

        bool compare(const FixedLiteral& leftFixedLiteral, const FixedLiteral& rightFixedLiteral) const;

        bool compare(const BooleanLiteral& leftBooleanLiteral, const BooleanLiteral& rightBooleanLiteral) const;

        bool compare(const TextLiteral& leftTextLiteral, const TextLiteral& rightTextLiteral) const;

        bool compare(const VariableReference& leftVariableReference,
                     const VariableReference& rightVariableReference) const;

        bool compare(const Call& leftCall, const Call& rightCall) const;

        bool compare(const UnaryOperation& leftUnaryOperation, const UnaryOperation& rightUnaryOperation) const;

        bool compare(const BinaryOperation& leftBinaryOperation, const BinaryOperation& rightBinaryOperation) const;

        bool compare(const Expression& leftExpression, const Expression& rightExpression) const;

        bool compare(const Comment& leftComment, const Comment& rightComment) const;

        bool compare(const SetVariable& leftSetVariable, const SetVariable& rightSetVariable) const;

        bool compare(const IfThenElse& leftIfThenElse, const IfThenElse& rightIfThenElse) const;

        bool compare(const Action& leftAction, const Action& rightAction) const;

        bool compare(const Event& leftEvent, const Event& rightEvent) const;

        bool compare(const Condition& leftCondition, const Condition& rightCondition) const;

        bool compare(const Trigger& leftTrigger, const Trigger& rightTrigger) const;

        bool compare(const Category& leftCategory, const Category& rightCategory) const;

        bool compare(const Variable& leftVariable, const Variable& rightVariable) const;

        bool compare(const PredefinedInitialValue& leftPredefinedInitialValue,
                     const PredefinedInitialValue& rightPredefinedInitialValue) const;

        bool compare(const TriggerMap& leftTriggerMap, const TriggerMap& rightTriggerMap) const;
    };

    template<class T>
    bool Spanned<T>::compareNodes(const Spanned<T>& spanned) const {
        return NodeComparator().compare(this->node, spanned.node);
    }
}
