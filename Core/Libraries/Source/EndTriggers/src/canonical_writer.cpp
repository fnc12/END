#include "canonical_writer.h"

#include "precedence.h"

#include "end_triggers/fixed_decimal.h"
#include "end_triggers/value_type.h"

#include <variant>

namespace etg {

    template<class... Entries>
    void CanonicalWriter::writeGroup(const std::vector<std::variant<Spanned<Entries>...>>& entries) {
        if (entries.empty()) {
            return;
        }
        this->out += '\n';
        for (const std::variant<Spanned<Entries>...>& entry: entries) {
            std::visit(
                [this](const auto& spannedLine) {
                    this->writeLine(spannedLine.node);
                },
                entry);
        }
    }

    CanonicalWriter::CanonicalWriter(std::string& out, const FunctionTable& functionTable) :
        out(out), functionTable(functionTable) {}

    void CanonicalWriter::write(const TriggerMap& triggerMap) {
        this->out += "etg ";
        this->out += std::to_string(triggerMap.formatVersion);
        this->out += '\n';
        this->writeGroup(triggerMap.categories);
        this->writeGroup(triggerMap.variables);
        this->writeGroup(triggerMap.predefinedInitialValues);
        // A comment sticks to the trigger after it: no blank line between them.
        bool afterComment = false;
        for (const std::variant<Spanned<Trigger>, Spanned<Comment>>& entry: triggerMap.triggers) {
            if (!afterComment) {
                this->out += '\n';
            }
            if (const auto* comment = std::get_if<Spanned<Comment>>(&entry)) {
                this->writeLine(comment->node);
                afterComment = true;
            } else {
                this->write(std::get<Spanned<Trigger>>(entry).node);
                afterComment = false;
            }
        }
    }

    void CanonicalWriter::write(const Trigger& trigger) {
        this->out += "trigger ";
        this->writeQuoted(trigger.name);
        if (!trigger.categoryName.empty()) {
            this->out += " category ";
            this->writeQuoted(trigger.categoryName);
        }
        if (!trigger.enabled) {
            this->out += " disabled";
        }
        if (!trigger.initiallyOn) {
            this->out += " initially_off";
        }
        this->out += " {\n";
        for (const Spanned<Comment>& comment: trigger.comments) {
            this->indent(1);
            this->writeLine(comment.node);
        }
        this->indent(1);
        this->out += "events {\n";
        for (const std::variant<Spanned<Event>, Spanned<Comment>>& entry: trigger.events) {
            this->indent(2);
            if (const auto* event = std::get_if<Spanned<Event>>(&entry)) {
                this->write(event->node.call);
            } else {
                this->write(std::get<Spanned<Comment>>(entry).node);
            }
            this->out += '\n';
        }
        this->indent(1);
        this->out += "}\n";
        if (!trigger.conditions.empty()) {
            this->indent(1);
            this->out += "conditions {\n";
            for (const std::variant<Spanned<Condition>, Spanned<Comment>>& entry: trigger.conditions) {
                this->indent(2);
                if (const auto* condition = std::get_if<Spanned<Condition>>(&entry)) {
                    this->write(condition->node.expression);
                } else {
                    this->write(std::get<Spanned<Comment>>(entry).node);
                }
                this->out += '\n';
            }
            this->indent(1);
            this->out += "}\n";
        }
        this->indent(1);
        this->out += "actions {\n";
        this->writeActions(trigger.actions, 2);
        this->indent(1);
        this->out += "}\n}\n";
    }

    void CanonicalWriter::write(const Expression& expression) {
        std::visit(
            [this](const auto& node) {
                this->write(node);
            },
            expression.node);
    }

    void CanonicalWriter::indent(int level) {
        this->out.append(static_cast<std::size_t>(level) * 2, ' ');
    }

    void CanonicalWriter::write(const Comment& comment) {
        this->out += "//";
        if (!comment.text.empty()) {
            this->out += ' ';
            this->out += comment.text;
        }
    }

    void CanonicalWriter::writeQuoted(std::string_view text) {
        this->out += '"';
        for (const char character: text) {
            if (character == '"' || character == '\\') {
                this->out += '\\';
            }
            this->out += character;
        }
        this->out += '"';
    }

    void CanonicalWriter::writeLine(const Category& category) {
        this->out += "category ";
        this->writeQuoted(category.name);
        this->out += '\n';
    }

    void CanonicalWriter::writeLine(const Variable& variable) {
        this->out += "variable ";
        this->out += valueTypeName(variable.valueType);
        this->out += ' ';
        this->out += variable.name;
        this->out += " = ";
        this->write(variable.initialExpression.node);
        this->out += '\n';
    }

    void CanonicalWriter::writeLine(const PredefinedInitialValue& predefinedInitialValue) {
        this->out += "initial ";
        this->write(predefinedInitialValue.variableReference.node);
        this->out += " = ";
        this->write(predefinedInitialValue.expression.node);
        this->out += '\n';
    }

    void CanonicalWriter::writeLine(const Comment& comment) {
        this->write(comment);
        this->out += '\n';
    }

    void CanonicalWriter::writeActions(const std::vector<Spanned<Action>>& actions, int level) {
        for (const Spanned<Action>& action: actions) {
            this->indent(level);
            std::visit(
                [this, level](const auto& node) {
                    this->writeAction(node, level);
                },
                action.node.node);
            this->out += '\n';
        }
    }

    void CanonicalWriter::writeAction(const Call& call, int) {
        this->write(call);
    }

    void CanonicalWriter::writeAction(const SetVariable& setVariable, int) {
        this->out += "set ";
        this->write(setVariable.variableReference.node);
        this->out += " = ";
        this->write(setVariable.expression.node);
    }

    void CanonicalWriter::writeAction(const IfThenElse& ifThenElse, int level) {
        this->out += "if ";
        this->write(ifThenElse.conditionExpression.node);
        this->out += " {\n";
        this->writeActions(ifThenElse.thenActions, level + 1);
        this->indent(level);
        this->out += '}';
        if (!ifThenElse.elseActions.empty()) {
            this->out += " else {\n";
            this->writeActions(ifThenElse.elseActions, level + 1);
            this->indent(level);
            this->out += '}';
        }
    }

    void CanonicalWriter::writeAction(const Comment& comment, int) {
        this->write(comment);
    }

    void CanonicalWriter::writeList(const std::vector<Spanned<Expression>>& expressions) {
        bool first = true;
        for (const Spanned<Expression>& expression: expressions) {
            if (!first) {
                this->out += ", ";
            }
            first = false;
            this->write(expression.node);
        }
    }

    void CanonicalWriter::write(const Call& call) {
        this->out += this->functionTable.at(call.functionId).id;
        this->out += '(';
        this->writeList(call.arguments);
        this->out += ')';
    }

    void CanonicalWriter::write(const VariableReference& variableReference) {
        this->out += variableReference.name;
        if (!variableReference.keys.empty()) {
            this->out += '[';
            this->writeList(variableReference.keys);
            this->out += ']';
        }
    }

    void CanonicalWriter::writeOperand(const Expression& expression, bool parentheses) {
        if (parentheses) {
            this->out += '(';
        }
        this->write(expression);
        if (parentheses) {
            this->out += ')';
        }
    }

    void CanonicalWriter::write(const IntegerLiteral& integerLiteral) {
        this->out += std::to_string(integerLiteral.value);
    }

    void CanonicalWriter::write(const FixedLiteral& fixedLiteral) {
        this->out += FixedDecimal().write(fixedLiteral.value);
    }

    void CanonicalWriter::write(const BooleanLiteral& booleanLiteral) {
        if (booleanLiteral.value) {
            this->out += "true";
        } else {
            this->out += "false";
        }
    }

    void CanonicalWriter::write(const TextLiteral& textLiteral) {
        this->writeQuoted(textLiteral.utf8);
    }

    void CanonicalWriter::write(const UnaryOperation& unaryOperation) {
        const Expression& operand = unaryOperation.expression->node;
        const Precedence operandPrecedence = precedenceOf(operand);
        if (unaryOperation.unaryOperator == UnaryOperator::logicalNot) {
            this->out += "not ";
            this->writeOperand(operand, operandPrecedence < Precedence::logicalNot);
            return;
        }
        // -x; a literal or another negation in parentheses, since "-5" is the literal -5 and "-1.5" the literal -1.5.
        const bool literal =
            std::holds_alternative<IntegerLiteral>(operand.node) || std::holds_alternative<FixedLiteral>(operand.node);
        this->out += '-';
        this->writeOperand(operand, operandPrecedence < Precedence::primary || literal);
    }

    void CanonicalWriter::write(const BinaryOperation& binaryOperation) {
        const Precedence precedence = precedenceOf(binaryOperation.binaryOperator);
        const Expression& leftExpression = binaryOperation.leftExpression->node;
        const Expression& rightExpression = binaryOperation.rightExpression->node;
        // Left associative, except comparisons, which do not chain.
        bool leftParentheses = precedenceOf(leftExpression) < precedence;
        if (precedence == Precedence::comparison) {
            leftParentheses = precedenceOf(leftExpression) <= precedence;
        }
        this->writeOperand(leftExpression, leftParentheses);
        this->out += ' ';
        this->out += operatorText(binaryOperation.binaryOperator);
        this->out += ' ';
        this->writeOperand(rightExpression, precedenceOf(rightExpression) <= precedence);
    }
}
