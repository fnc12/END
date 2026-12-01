#include "argument_finder.h"

#include "trigger_lines.h"

#include "overloaded.h"

#include <optional>

namespace end_editor {

    namespace {
        using Slot = ArgumentFinder::Slot;

        // One step down from a slot; none when the step does not fit what is there.
        std::optional<Slot> stepInto(const Slot& slot, const ArgumentStep& argumentStep) {
            if (const auto* variableReference = std::get_if<etg::VariableReference*>(&slot)) {
                if (argumentStep.argumentStepKind == ArgumentStepKind::key &&
                    argumentStep.index < (*variableReference)->keys.size()) {
                    return Slot{&(*variableReference)->keys.at(argumentStep.index).node};
                }
                return std::nullopt;
            }
            auto* expression = std::get<etg::Expression*>(slot);
            switch (argumentStep.argumentStepKind) {
                case ArgumentStepKind::argument:
                    if (auto* call = std::get_if<etg::Call>(&expression->node);
                        call && argumentStep.index < call->arguments.size()) {
                        return Slot{&call->arguments.at(argumentStep.index).node};
                    }
                    return std::nullopt;
                case ArgumentStepKind::key:
                    if (auto* variableReference = std::get_if<etg::VariableReference>(&expression->node);
                        variableReference && argumentStep.index < variableReference->keys.size()) {
                        return Slot{&variableReference->keys.at(argumentStep.index).node};
                    }
                    return std::nullopt;
                case ArgumentStepKind::left:
                    if (auto* binaryOperation = std::get_if<etg::BinaryOperation>(&expression->node);
                        binaryOperation && binaryOperation->leftExpression) {
                        return Slot{&binaryOperation->leftExpression->node};
                    }
                    return std::nullopt;
                case ArgumentStepKind::right:
                    if (auto* binaryOperation = std::get_if<etg::BinaryOperation>(&expression->node);
                        binaryOperation && binaryOperation->rightExpression) {
                        return Slot{&binaryOperation->rightExpression->node};
                    }
                    return std::nullopt;
                case ArgumentStepKind::operand:
                    if (auto* unaryOperation = std::get_if<etg::UnaryOperation>(&expression->node);
                        unaryOperation && unaryOperation->expression) {
                        return Slot{&unaryOperation->expression->node};
                    }
                    return std::nullopt;
                default:
                    return std::nullopt;
            }
        }

        // The first step, from the line itself.
        std::optional<Slot> firstStep(const TriggerLines::LineNode& lineNode, const ArgumentStep& argumentStep) {
            const auto callArgument = [&](etg::Call& call) -> std::optional<Slot> {
                if (argumentStep.argumentStepKind == ArgumentStepKind::argument &&
                    argumentStep.index < call.arguments.size()) {
                    return Slot{&call.arguments.at(argumentStep.index).node};
                }
                return std::nullopt;
            };
            return std::visit(Overloaded{[&](etg::Event* event) {
                                             return callArgument(event->call);
                                         },
                                         [&](etg::Condition* condition) -> std::optional<Slot> {
                                             if (argumentStep.argumentStepKind == ArgumentStepKind::condition) {
                                                 return Slot{&condition->expression};
                                             }
                                             return std::nullopt;
                                         },
                                         [&](etg::Action* action) -> std::optional<Slot> {
                                             if (auto* call = std::get_if<etg::Call>(&action->node)) {
                                                 return callArgument(*call);
                                             }
                                             if (auto* setVariable = std::get_if<etg::SetVariable>(&action->node)) {
                                                 if (argumentStep.argumentStepKind == ArgumentStepKind::variable) {
                                                     return Slot{&setVariable->variableReference.node};
                                                 }
                                                 if (argumentStep.argumentStepKind == ArgumentStepKind::value) {
                                                     return Slot{&setVariable->expression.node};
                                                 }
                                                 return std::nullopt;
                                             }
                                             if (auto* ifThenElse = std::get_if<etg::IfThenElse>(&action->node)) {
                                                 if (argumentStep.argumentStepKind == ArgumentStepKind::condition) {
                                                     return Slot{&ifThenElse->conditionExpression.node};
                                                 }
                                             }
                                             return std::nullopt;
                                         },
                                         [&](etg::Comment*) -> std::optional<Slot> {
                                             return std::nullopt;
                                         }},
                              lineNode);
        }
    }

    std::variant<ArgumentFinder::Slot, std::string> ArgumentFinder::find(etg::Trigger& trigger,
                                                                         const ArgumentPath& argumentPath) const {
        const TriggerLines triggerLines;
        auto found = triggerLines.find(trigger, argumentPath.linePath);
        if (auto* error = std::get_if<std::string>(&found)) {
            return std::move(*error);
        }
        const auto noArgument = "No argument " + argumentPath.describe() + " in this trigger";
        if (argumentPath.argumentSteps.empty()) {
            return noArgument;
        }
        auto slot = firstStep(std::get<TriggerLines::LineNode>(found), argumentPath.argumentSteps.front());
        for (std::size_t step = 1; slot && step < argumentPath.argumentSteps.size(); ++step) {
            slot = stepInto(*slot, argumentPath.argumentSteps.at(step));
        }
        if (!slot) {
            return noArgument;
        }
        return *slot;
    }
}
