#include "engine_term_help.h"

#include "overloaded.h"

#include <algorithm>
#include <string_view>

namespace end_editor {

    EngineTermHelp::EngineTermHelp(const etg::FunctionTable& functionTable) : functionTable(functionTable) {}

    std::string EngineTermHelp::of(const etg::Event& event) const {
        std::vector<etg::FunctionId> functionIds;
        this->collect(event.call, functionIds);
        return this->join(functionIds);
    }

    std::string EngineTermHelp::of(const etg::Condition& condition) const {
        std::vector<etg::FunctionId> functionIds;
        this->collect(condition.expression, functionIds);
        return this->join(functionIds);
    }

    std::string EngineTermHelp::of(const etg::Action& action) const {
        std::vector<etg::FunctionId> functionIds;
        std::visit(Overloaded{[&](const etg::Call& call) {
                                  this->collect(call, functionIds);
                              },
                              [&](const etg::SetVariable& setVariable) {
                                  for (const auto& key: setVariable.variableReference.node.keys) {
                                      this->collect(key.node, functionIds);
                                  }
                                  this->collect(setVariable.expression.node, functionIds);
                              },
                              [&](const etg::IfThenElse& ifThenElse) {
                                  this->collect(ifThenElse.conditionExpression.node, functionIds);
                              },
                              [](const etg::Comment&) {}},
                   action.node);
        return this->join(functionIds);
    }

    void EngineTermHelp::collect(const etg::Call& call, std::vector<etg::FunctionId>& functionIds) const {
        functionIds.push_back(call.functionId);
        for (const auto& argument: call.arguments) {
            this->collect(argument.node, functionIds);
        }
    }

    void EngineTermHelp::collect(const etg::Expression& expression, std::vector<etg::FunctionId>& functionIds) const {
        std::visit(Overloaded{[&](const etg::Call& call) {
                                  this->collect(call, functionIds);
                              },
                              [&](const etg::VariableReference& variableReference) {
                                  for (const auto& key: variableReference.keys) {
                                      this->collect(key.node, functionIds);
                                  }
                              },
                              [&](const etg::UnaryOperation& unaryOperation) {
                                  this->collect(unaryOperation.expression->node, functionIds);
                              },
                              [&](const etg::BinaryOperation& binaryOperation) {
                                  this->collect(binaryOperation.leftExpression->node, functionIds);
                                  this->collect(binaryOperation.rightExpression->node, functionIds);
                              },
                              [](const auto&) {}},
                   expression.node);
    }

    std::string EngineTermHelp::join(const std::vector<etg::FunctionId>& functionIds) const {
        std::string text;
        std::vector<std::string_view> written;
        for (const etg::FunctionId functionId: functionIds) {
            if (functionId >= this->functionTable.functions().size()) {
                continue;
            }
            const auto& functionEntry = this->functionTable.at(functionId);
            // kind_of("...") and object.is_kind_of explain the same term: it is written once.
            if (functionEntry.help.empty() ||
                std::find(written.begin(), written.end(), functionEntry.help) != written.end()) {
                continue;
            }
            written.push_back(functionEntry.help);
            if (!text.empty()) {
                text += "\n\n";
            }
            text += functionEntry.id;
            text += ": ";
            text += functionEntry.help;
        }
        return text;
    }
}
