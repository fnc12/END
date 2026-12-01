#include "canonical_writer.h"

#include "precedence.h"

#include "end_triggers/value_type.h"

#include <variant>

namespace etg {

    template<class Entry>
    void CanonicalWriter::writeGroup(const std::vector<Entry>& entries) {
        if (entries.empty()) {
            return;
        }
        this->out += '\n';
        for (const Entry& entry: entries) {
            std::visit(
                [this](const auto& line) {
                    this->writeLine(line);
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
        for (const std::variant<Trigger, Comment>& entry: triggerMap.triggers) {
            if (!afterComment) {
                this->out += '\n';
            }
            if (const auto* comment = std::get_if<Comment>(&entry)) {
                this->writeLine(*comment);
                afterComment = true;
            } else {
                this->write(std::get<Trigger>(entry));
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
        for (const Comment& comment: trigger.comments) {
            this->indent(1);
            this->writeLine(comment);
        }
        this->indent(1);
        this->out += "events {\n";
        for (const std::variant<Event, Comment>& entry: trigger.events) {
            this->indent(2);
            if (const auto* event = std::get_if<Event>(&entry)) {
                this->write(event->call);
            } else {
                this->write(std::get<Comment>(entry));
            }
            this->out += '\n';
        }
        this->indent(1);
        this->out += "}\n";
        if (!trigger.conditions.empty()) {
            this->indent(1);
            this->out += "conditions {\n";
            for (const std::variant<Condition, Comment>& entry: trigger.conditions) {
                this->indent(2);
                if (const auto* condition = std::get_if<Condition>(&entry)) {
                    this->write(condition->expression);
                } else {
                    this->write(std::get<Comment>(entry));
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
        this->write(variable.initialExpression);
        this->out += '\n';
    }

    void CanonicalWriter::writeLine(const PredefinedInitialValue& predefinedInitialValue) {
        this->out += "initial ";
        this->write(predefinedInitialValue.variableReference);
        this->out += " = ";
        this->write(predefinedInitialValue.expression);
        this->out += '\n';
    }

    void CanonicalWriter::writeLine(const Comment& comment) {
        this->write(comment);
        this->out += '\n';
    }

    void CanonicalWriter::writeActions(const std::vector<Action>& actions, int level) {
        for (const Action& action: actions) {
            this->indent(level);
            std::visit(
                [this, level](const auto& node) {
                    this->writeAction(node, level);
                },
                action.node);
            this->out += '\n';
        }
    }

    void CanonicalWriter::writeAction(const Call& call, int) {
        this->write(call);
    }

    void CanonicalWriter::writeAction(const SetVariable& setVariable, int) {
        this->out += "set ";
        this->write(setVariable.variableReference);
        this->out += " = ";
        this->write(setVariable.expression);
    }

    void CanonicalWriter::writeAction(const IfThenElse& ifThenElse, int level) {
        this->out += "if ";
        this->write(ifThenElse.conditionExpression);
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

    void CanonicalWriter::writeList(const std::vector<Expression>& expressions) {
        bool first = true;
        for (const Expression& expression: expressions) {
            if (!first) {
                this->out += ", ";
            }
            first = false;
            this->write(expression);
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
        const Expression& operand = *unaryOperation.expression;
        const Precedence operandPrecedence = precedenceOf(operand);
        if (unaryOperation.unaryOperator == UnaryOperator::logicalNot) {
            this->out += "not ";
            this->writeOperand(operand, operandPrecedence < Precedence::logicalNot);
            return;
        }
        // -x; a literal or another negation in parentheses, since "-5" is the literal -5.
        const bool literal = std::holds_alternative<IntegerLiteral>(operand.node);
        this->out += '-';
        this->writeOperand(operand, operandPrecedence < Precedence::primary || literal);
    }

    void CanonicalWriter::write(const BinaryOperation& binaryOperation) {
        const Precedence precedence = precedenceOf(binaryOperation.binaryOperator);
        const Expression& leftExpression = *binaryOperation.leftExpression;
        const Expression& rightExpression = *binaryOperation.rightExpression;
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
