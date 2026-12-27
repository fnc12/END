#include "phrase_builder.h"

#include "overloaded.h"

#include "end_triggers/expression_typer.h"
#include "end_triggers/fixed_decimal.h"
#include "end_triggers/printer.h"

namespace end_editor {

    namespace {
        // How the GUI writes an operator: × for *, ≥ for >=, "mod" for %.
        std::string_view operatorWord(etg::BinaryOperator binaryOperator) {
            switch (binaryOperator) {
                case etg::BinaryOperator::multiply:
                    return "×";
                case etg::BinaryOperator::wrappingMultiply:
                    return "&×";
                case etg::BinaryOperator::remainder:
                    return "mod";
                case etg::BinaryOperator::equal:
                    return "=";
                case etg::BinaryOperator::notEqual:
                    return "≠";
                case etg::BinaryOperator::lessOrEqual:
                    return "≤";
                case etg::BinaryOperator::greaterOrEqual:
                    return "≥";
                default:
                    return etg::operatorText(binaryOperator);
            }
        }

        // Operators whose two sides are integers: arithmetic and < <= > >=.
        bool takesIntegers(etg::BinaryOperator binaryOperator) {
            return etg::isArithmetic(binaryOperator) ||
                   (etg::isComparison(binaryOperator) && binaryOperator != etg::BinaryOperator::equal &&
                    binaryOperator != etg::BinaryOperator::notEqual);
        }

        std::string valueTypeText(const std::optional<etg::ValueType>& valueType) {
            if (!valueType) {
                return "";
            }
            return std::string(etg::valueTypeName(*valueType));
        }
    }

    PhraseBuilder::PhraseBuilder(const etg::TriggerMap& triggerMap, const etg::FunctionTable& functionTable) :
        triggerMap(triggerMap), functionTable(functionTable) {}

    void
    PhraseBuilder::appendText(std::vector<PhrasePart>& phraseParts, std::string_view text, const Slot* owner) const {
        if (text.empty()) {
            return;
        }
        const auto path = owner ? std::string_view(owner->path) : std::string_view();
        if (!phraseParts.empty() && phraseParts.back().path == path) {
            phraseParts.back().text += text;
            return;
        }
        PhrasePart phrasePart;
        phrasePart.text = std::string(text);
        if (owner) {
            phrasePart.path = owner->path;
            phrasePart.valueType = valueTypeText(owner->valueType);
            phrasePart.slot = std::string(owner->slot);
            phrasePart.textForm = owner->textForm;
            phrasePart.depth = owner->depth;
        }
        phraseParts.push_back(std::move(phrasePart));
    }

    void PhraseBuilder::appendCall(std::vector<PhrasePart>& phraseParts,
                                   const etg::Call& call,
                                   std::string_view path,
                                   const Slot* owner,
                                   int depth) const {
        if (call.functionId >= this->functionTable.functions().size()) {
            this->appendText(phraseParts, "?", owner);
            return;
        }
        const auto& functionEntry = this->functionTable.at(call.functionId);
        const auto phrase = functionEntry.phrase;
        std::size_t position = 0;
        while (position < phrase.size()) {
            const auto open = phrase.find('{', position);
            if (open == std::string_view::npos) {
                this->appendText(phraseParts, phrase.substr(position), owner);
                break;
            }
            const auto close = phrase.find('}', open);
            if (close == std::string_view::npos) {
                this->appendText(phraseParts, phrase.substr(position), owner);
                break;
            }
            this->appendText(phraseParts, phrase.substr(position, open - position), owner);
            std::size_t index = 0;
            for (const char digit: phrase.substr(open + 1, close - open - 1)) {
                index = index * 10 + std::size_t(digit - '0');
            }
            if (index < call.arguments.size()) {
                Slot child;
                child.path = std::string(path) + "/argument/" + std::to_string(index);
                if (index < functionEntry.parameters.size()) {
                    child.valueType = functionEntry.parameters[index].valueType;
                }
                child.depth = depth;
                if (owner) {
                    this->appendChild(phraseParts, call.arguments.at(index).node, *owner, std::move(child));
                } else {
                    this->appendArgument(phraseParts, call.arguments.at(index).node, std::move(child));
                }
            }
            position = close + 1;
        }
    }

    void PhraseBuilder::appendChild(std::vector<PhrasePart>& phraseParts,
                                    const etg::Expression& expression,
                                    const Slot& owner,
                                    Slot slot) const {
        bool parentheses = std::holds_alternative<etg::BinaryOperation>(expression.node);
        if (const auto* call = std::get_if<etg::Call>(&expression.node)) {
            parentheses = !call->arguments.empty();
        }
        if (parentheses) {
            this->appendText(phraseParts, "(", &owner);
        }
        this->appendArgument(phraseParts, expression, std::move(slot));
        if (parentheses) {
            this->appendText(phraseParts, ")", &owner);
        }
    }

    void PhraseBuilder::appendOperand(std::vector<PhrasePart>& phraseParts,
                                      const etg::Expression& expression,
                                      const Slot& owner,
                                      Slot slot,
                                      etg::BinaryOperator binaryOperator) const {
        if (etg::isLogical(binaryOperator)) {
            const auto* binaryOperation = std::get_if<etg::BinaryOperation>(&expression.node);
            if (std::holds_alternative<etg::Call>(expression.node) ||
                (binaryOperation && binaryOperation->binaryOperator == binaryOperator)) {
                this->appendArgument(phraseParts, expression, std::move(slot));
                return;
            }
        }
        this->appendChild(phraseParts, expression, owner, std::move(slot));
    }

    void PhraseBuilder::appendVariable(std::vector<PhrasePart>& phraseParts,
                                       const etg::VariableReference& variableReference,
                                       Slot slot) const {
        if (slot.textForm.empty()) {
            slot.textForm = etg::Printer(this->functionTable).print(variableReference);
        }
        const auto* predefined = this->functionTable.findPredefinedVariable(variableReference.name);
        if (!predefined) {
            this->appendText(phraseParts, variableReference.name, &slot);
            return;
        }
        this->appendText(phraseParts, predefined->displayName, &slot);
        for (std::size_t index = 0; index < variableReference.keys.size(); ++index) {
            this->appendText(phraseParts, index == 0 ? " of " : ", ", &slot);
            Slot key;
            key.path = slot.path + "/key/" + std::to_string(index);
            if (index < predefined->keyValueTypes.size()) {
                key.valueType = predefined->keyValueTypes[index];
            }
            key.depth = slot.depth + 1;
            this->appendArgument(phraseParts, variableReference.keys.at(index).node, std::move(key));
        }
    }

    void PhraseBuilder::appendArgument(std::vector<PhrasePart>& phraseParts,
                                       const etg::Expression& expression,
                                       Slot slot) const {
        slot.textForm = etg::Printer(this->functionTable).print(expression);
        const etg::ExpressionTyper expressionTyper(this->triggerMap, this->functionTable);
        std::visit(
            Overloaded{
                [&](const etg::IntegerLiteral& integerLiteral) {
                    this->appendText(phraseParts, std::to_string(integerLiteral.value), &slot);
                },
                [&](const etg::FixedLiteral& fixedLiteral) {
                    this->appendText(phraseParts, etg::FixedDecimal().write(fixedLiteral.value), &slot);
                },
                [&](const etg::BooleanLiteral& booleanLiteral) {
                    this->appendText(phraseParts, booleanLiteral.value ? "true" : "false", &slot);
                },
                [&](const etg::TextLiteral& textLiteral) {
                    this->appendText(phraseParts, "\"" + textLiteral.utf8 + "\"", &slot);
                },
                [&](const etg::VariableReference& variableReference) {
                    this->appendVariable(phraseParts, variableReference, slot);
                },
                [&](const etg::Call& call) {
                    this->appendCall(phraseParts, call, slot.path, &slot, slot.depth + 1);
                },
                [&](const etg::UnaryOperation& unaryOperation) {
                    const bool logical = unaryOperation.unaryOperator == etg::UnaryOperator::logicalNot;
                    this->appendText(phraseParts, logical ? "not " : "-", &slot);
                    if (unaryOperation.expression) {
                        Slot operand;
                        operand.path = slot.path + "/operand";
                        // - of an integer or of a fixed number: the operand is what the negation is.
                        operand.valueType = expressionTyper.typeOf(expression);
                        operand.depth = slot.depth + 1;
                        this->appendChild(phraseParts, unaryOperation.expression->node, slot, std::move(operand));
                    }
                },
                [&](const etg::BinaryOperation& binaryOperation) {
                    const auto binaryOperator = binaryOperation.binaryOperator;
                    Slot left;
                    left.path = slot.path + "/left";
                    left.depth = slot.depth + 1;
                    Slot right;
                    right.path = slot.path + "/right";
                    right.depth = slot.depth + 1;
                    if (etg::isLogical(binaryOperator)) {
                        left.valueType = etg::ValueType::boolean;
                        right.valueType = etg::ValueType::boolean;
                    } else if (takesIntegers(binaryOperator)) {
                        // Two integers, or two fixed numbers when either side is one (END-SANDWORM-PLAN.md 5.5).
                        etg::ValueType operandType = etg::ValueType::integer;
                        const auto isFixed = [&](const auto& operand) {
                            return operand && expressionTyper.typeOf(operand->node) == etg::ValueType::fixed;
                        };
                        if (isFixed(binaryOperation.leftExpression) || isFixed(binaryOperation.rightExpression)) {
                            operandType = etg::ValueType::fixed;
                        }
                        left.valueType = operandType;
                        right.valueType = operandType;
                    } else {
                        // = and ≠: each side is what the other one is.
                        if (binaryOperation.rightExpression) {
                            left.valueType = expressionTyper.typeOf(binaryOperation.rightExpression->node);
                        }
                        if (binaryOperation.leftExpression) {
                            right.valueType = expressionTyper.typeOf(binaryOperation.leftExpression->node);
                        }
                    }
                    if (binaryOperation.leftExpression) {
                        this->appendOperand(phraseParts,
                                            binaryOperation.leftExpression->node,
                                            slot,
                                            std::move(left),
                                            binaryOperator);
                    }
                    this->appendText(phraseParts, " " + std::string(operatorWord(binaryOperator)) + " ", &slot);
                    if (binaryOperation.rightExpression) {
                        this->appendOperand(phraseParts,
                                            binaryOperation.rightExpression->node,
                                            slot,
                                            std::move(right),
                                            binaryOperator);
                    }
                }},
            expression.node);
    }

    std::vector<PhrasePart> PhraseBuilder::build(const etg::Event& event, std::string_view linePath) const {
        std::vector<PhrasePart> phraseParts;
        this->appendCall(phraseParts, event.call, linePath, nullptr, 1);
        return phraseParts;
    }

    std::vector<PhrasePart> PhraseBuilder::build(const etg::Condition& condition, std::string_view linePath) const {
        std::vector<PhrasePart> phraseParts;
        Slot slot;
        slot.path = std::string(linePath) + "/condition";
        slot.valueType = etg::ValueType::boolean;
        this->appendArgument(phraseParts, condition.expression, std::move(slot));
        return phraseParts;
    }

    std::vector<PhrasePart> PhraseBuilder::build(const etg::Action& action, std::string_view linePath) const {
        std::vector<PhrasePart> phraseParts;
        const etg::ExpressionTyper expressionTyper(this->triggerMap, this->functionTable);
        std::visit(
            Overloaded{[&](const etg::Call& call) {
                           this->appendCall(phraseParts, call, linePath, nullptr, 1);
                       },
                       [&](const etg::SetVariable& setVariable) {
                           const auto valueType = expressionTyper.typeOf(setVariable.variableReference.node);
                           this->appendText(phraseParts, "Set ", nullptr);
                           Slot variable;
                           variable.path = std::string(linePath) + "/variable";
                           variable.valueType = valueType;
                           variable.slot = "variable";
                           this->appendVariable(phraseParts, setVariable.variableReference.node, std::move(variable));
                           this->appendText(phraseParts, " to ", nullptr);
                           Slot value;
                           value.path = std::string(linePath) + "/value";
                           value.valueType = valueType;
                           this->appendArgument(phraseParts, setVariable.expression.node, std::move(value));
                       },
                       [&](const etg::IfThenElse& ifThenElse) {
                           this->appendText(phraseParts, "If ", nullptr);
                           Slot condition;
                           condition.path = std::string(linePath) + "/condition";
                           condition.valueType = etg::ValueType::boolean;
                           this->appendArgument(phraseParts, ifThenElse.conditionExpression.node, std::move(condition));
                       },
                       [&](const etg::Comment& comment) {
                           this->appendText(phraseParts, comment.text, nullptr);
                       }},
            action.node);
        return phraseParts;
    }

    std::vector<PhrasePart> PhraseBuilder::plain(std::vector<PhrasePart> phraseParts) const {
        std::vector<PhrasePart> plainParts;
        for (const auto& phrasePart: phraseParts) {
            this->appendText(plainParts, phrasePart.text, nullptr);
        }
        return plainParts;
    }

    std::string PhraseBuilder::join(const std::vector<PhrasePart>& phraseParts) const {
        std::string text;
        for (const auto& phrasePart: phraseParts) {
            text += phrasePart.text;
        }
        return text;
    }
}
