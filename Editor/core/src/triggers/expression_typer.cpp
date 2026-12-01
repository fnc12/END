#include "expression_typer.h"

#include "overloaded.h"

namespace end_editor {

    ExpressionTyper::ExpressionTyper(const etg::TriggerMap& triggerMap, const etg::FunctionTable& functionTable) :
        triggerMap(triggerMap), functionTable(functionTable) {}

    std::optional<etg::ValueType> ExpressionTyper::typeOf(const etg::VariableReference& variableReference) const {
        if (const auto* predefined = this->functionTable.findPredefinedVariable(variableReference.name)) {
            return predefined->valueType;
        }
        for (const auto& entry: this->triggerMap.variables) {
            const auto* variable = std::get_if<etg::Spanned<etg::Variable>>(&entry);
            if (variable && variable->node.name == variableReference.name) {
                return variable->node.valueType;
            }
        }
        return std::nullopt;
    }

    std::optional<etg::ValueType> ExpressionTyper::typeOf(const etg::Expression& expression) const {
        using Result = std::optional<etg::ValueType>;
        return std::visit(Overloaded{[](const etg::IntegerLiteral&) -> Result {
                                         return etg::ValueType::integer;
                                     },
                                     [](const etg::BooleanLiteral&) -> Result {
                                         return etg::ValueType::boolean;
                                     },
                                     [](const etg::TextLiteral&) -> Result {
                                         return etg::ValueType::text;
                                     },
                                     [this](const etg::VariableReference& variableReference) -> Result {
                                         return this->typeOf(variableReference);
                                     },
                                     [this](const etg::Call& call) -> Result {
                                         if (call.functionId >= this->functionTable.functions().size()) {
                                             return std::nullopt;
                                         }
                                         return this->functionTable.at(call.functionId).returnValueType;
                                     },
                                     [](const etg::UnaryOperation& unaryOperation) -> Result {
                                         if (unaryOperation.unaryOperator == etg::UnaryOperator::logicalNot) {
                                             return etg::ValueType::boolean;
                                         }
                                         return etg::ValueType::integer;
                                     },
                                     [](const etg::BinaryOperation& binaryOperation) -> Result {
                                         switch (binaryOperation.binaryOperator) {
                                             case etg::BinaryOperator::equal:
                                             case etg::BinaryOperator::notEqual:
                                             case etg::BinaryOperator::less:
                                             case etg::BinaryOperator::lessOrEqual:
                                             case etg::BinaryOperator::greater:
                                             case etg::BinaryOperator::greaterOrEqual:
                                             case etg::BinaryOperator::logicalAnd:
                                             case etg::BinaryOperator::logicalOr:
                                                 return etg::ValueType::boolean;
                                             default:
                                                 return etg::ValueType::integer;
                                         }
                                     }},
                          expression.node);
    }
}
