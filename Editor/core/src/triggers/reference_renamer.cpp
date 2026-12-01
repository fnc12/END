#include "reference_renamer.h"

#include "overloaded.h"

#include <functional>
#include <string>

namespace end_editor {

    namespace {
        // Visits every expression of the set (outermost first) and every variable reference that is
        // not an expression (a set line's variable), in place.
        class ExpressionWalker {
          public:
            ExpressionWalker(std::function<void(etg::Expression&)> onExpression,
                             std::function<void(etg::VariableReference&)> onVariableReference) :
                onExpression(std::move(onExpression)), onVariableReference(std::move(onVariableReference)) {}

            void walk(etg::TriggerMap& triggerMap) const {
                for (auto& entry: triggerMap.variables) {
                    if (auto* variable = std::get_if<etg::Spanned<etg::Variable>>(&entry)) {
                        this->walk(variable->node.initialExpression.node);
                    }
                }
                for (auto& entry: triggerMap.predefinedInitialValues) {
                    if (auto* initial = std::get_if<etg::Spanned<etg::PredefinedInitialValue>>(&entry)) {
                        this->walk(initial->node.variableReference.node);
                        this->walk(initial->node.expression.node);
                    }
                }
                for (auto& entry: triggerMap.triggers) {
                    if (auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry)) {
                        this->walk(trigger->node);
                    }
                }
            }

          private:
            void walk(etg::Trigger& trigger) const {
                for (auto& entry: trigger.events) {
                    if (auto* event = std::get_if<etg::Spanned<etg::Event>>(&entry)) {
                        this->walkArguments(event->node.call);
                    }
                }
                for (auto& entry: trigger.conditions) {
                    if (auto* condition = std::get_if<etg::Spanned<etg::Condition>>(&entry)) {
                        this->walk(condition->node.expression);
                    }
                }
                this->walk(trigger.actions);
            }

            void walk(std::vector<etg::Spanned<etg::Action>>& actions) const {
                for (auto& action: actions) {
                    std::visit(Overloaded{[this](etg::Call& call) {
                                              this->walkArguments(call);
                                          },
                                          [this](etg::SetVariable& setVariable) {
                                              this->walk(setVariable.variableReference.node);
                                              this->walk(setVariable.expression.node);
                                          },
                                          [this](etg::IfThenElse& ifThenElse) {
                                              this->walk(ifThenElse.conditionExpression.node);
                                              this->walk(ifThenElse.thenActions);
                                              this->walk(ifThenElse.elseActions);
                                          },
                                          [](etg::Comment&) {}},
                               action.node.node);
                }
            }

            void walk(etg::VariableReference& variableReference) const {
                this->onVariableReference(variableReference);
                for (auto& key: variableReference.keys) {
                    this->walk(key.node);
                }
            }

            void walkArguments(etg::Call& call) const {
                for (auto& argument: call.arguments) {
                    this->walk(argument.node);
                }
            }

            void walk(etg::Expression& expression) const {
                this->onExpression(expression);
                std::visit(Overloaded{[this](etg::VariableReference& variableReference) {
                                          for (auto& key: variableReference.keys) {
                                              this->walk(key.node);
                                          }
                                      },
                                      [this](etg::Call& call) {
                                          this->walkArguments(call);
                                      },
                                      [this](etg::UnaryOperation& unaryOperation) {
                                          if (unaryOperation.expression) {
                                              this->walk(unaryOperation.expression->node);
                                          }
                                      },
                                      [this](etg::BinaryOperation& binaryOperation) {
                                          if (binaryOperation.leftExpression) {
                                              this->walk(binaryOperation.leftExpression->node);
                                          }
                                          if (binaryOperation.rightExpression) {
                                              this->walk(binaryOperation.rightExpression->node);
                                          }
                                      },
                                      [](auto&) {}},
                           expression.node);
            }

            std::function<void(etg::Expression&)> onExpression;
            std::function<void(etg::VariableReference&)> onVariableReference;
        };
    }

    void ReferenceRenamer::renameTrigger(etg::TriggerMap& triggerMap,
                                         std::optional<etg::FunctionId> triggerFunctionId,
                                         std::string_view name,
                                         std::string_view newName) const {
        if (!triggerFunctionId) {
            return;
        }
        const ExpressionWalker expressionWalker(
            [&](etg::Expression& expression) {
                auto* call = std::get_if<etg::Call>(&expression.node);
                if (!call || call->functionId != *triggerFunctionId || call->arguments.size() != 1) {
                    return;
                }
                auto* textLiteral = std::get_if<etg::TextLiteral>(&call->arguments.front().node.node);
                if (textLiteral && textLiteral->utf8 == name) {
                    textLiteral->utf8 = std::string(newName);
                }
            },
            [](etg::VariableReference&) {});
        expressionWalker.walk(triggerMap);
    }

    void ReferenceRenamer::renameVariable(etg::TriggerMap& triggerMap,
                                          std::string_view name,
                                          std::string_view newName) const {
        const auto rename = [&](etg::VariableReference& variableReference) {
            if (variableReference.name == name && variableReference.keys.empty()) {
                variableReference.name = std::string(newName);
            }
        };
        const ExpressionWalker expressionWalker(
            [&](etg::Expression& expression) {
                if (auto* variableReference = std::get_if<etg::VariableReference>(&expression.node)) {
                    rename(*variableReference);
                }
            },
            rename);
        expressionWalker.walk(triggerMap);
    }
}
