#pragma once

#include "end_triggers/action.h"
#include "end_triggers/expression.h"
#include "end_triggers/function_table.h"
#include "end_triggers/trigger.h"
#include "end_triggers/trigger_map.h"

#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace etg {

    // Appends the canonical text of a node to out: two spaces per level, one line per statement,
    // spaces around binary operators, the fewest parentheses the precedence needs, the top-level
    // groups in a fixed order (categories, variables, initial values, triggers) after one blank
    // line each, and one blank line before every trigger and every run of comments between them.
    // Positions are not looked at: the text of a node is the same wherever it was written.
    class CanonicalWriter {
      public:
        CanonicalWriter(std::string& out, const FunctionTable& functionTable);

        void write(const TriggerMap& triggerMap);

        void write(const Trigger& trigger);

        void write(const Expression& expression);

        // One line's parts, without indentation or line break: a call, a variable with its keys,
        // a comment ("// text").
        void write(const Call& call);

        void write(const VariableReference& variableReference);

        void write(const Comment& comment);

      private:
        std::string& out;
        const FunctionTable& functionTable;

        void indent(int level);

        void writeQuoted(std::string_view text);

        // One line of a top-level group: a category, variable, initial value, or a comment.
        void writeLine(const Category& category);

        void writeLine(const Variable& variable);

        void writeLine(const PredefinedInitialValue& predefinedInitialValue);

        void writeLine(const Comment& comment);

        template<class... Entries>
        void writeGroup(const std::vector<std::variant<Spanned<Entries>...>>& entries);

        void writeActions(const std::vector<Spanned<Action>>& actions, int level);

        void writeAction(const Call& call, int level);

        void writeAction(const SetVariable& setVariable, int level);

        void writeAction(const IfThenElse& ifThenElse, int level);

        void writeAction(const Comment& comment, int level);

        void writeList(const std::vector<Spanned<Expression>>& expressions);

        void writeOperand(const Expression& expression, bool parentheses);

        void write(const IntegerLiteral& integerLiteral);

        // The shortest decimal that reads back to the value (FixedDecimal::write): 1.5, -0.25, 2.0.
        void write(const FixedLiteral& fixedLiteral);

        void write(const BooleanLiteral& booleanLiteral);

        void write(const TextLiteral& textLiteral);

        void write(const UnaryOperation& unaryOperation);

        void write(const BinaryOperation& binaryOperation);
    };
}
