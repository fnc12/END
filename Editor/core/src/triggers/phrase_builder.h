#pragma once

#include "phrase_part.h"

#include "end_triggers/action.h"
#include "end_triggers/comment.h"
#include "end_triggers/condition.h"
#include "end_triggers/event.h"
#include "end_triggers/function_table.h"
#include "end_triggers/trigger_map.h"
#include "end_triggers/value_type.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // A line as the GUI shows it (END-TRIGGERS-DESIGN.md 6.3): its function's phrase with the
    // arguments put in, WC3 style; every argument is a part with its path, nested calls and
    // operations too, so each can be clicked and changed. "Set Deposit amount of Object type
    // "TechOilDerrick" to (100 + (20 × TensionLevel))". For reading only: never parsed back.
    class PhraseBuilder {
      public:
        PhraseBuilder(const etg::TriggerMap& triggerMap, const etg::FunctionTable& functionTable);

        // `linePath` is the line's path as text ("actions/2"); the arguments' paths start with it.
        std::vector<PhrasePart> build(const etg::Event& event, std::string_view linePath) const;

        std::vector<PhrasePart> build(const etg::Condition& condition, std::string_view linePath) const;

        std::vector<PhrasePart> build(const etg::Action& action, std::string_view linePath) const;

        // Plain text only: a line turned off is shown, not edited.
        std::vector<PhrasePart> plain(std::vector<PhrasePart> phraseParts) const;

        // The parts' text, joined.
        std::string join(const std::vector<PhrasePart>& phraseParts) const;

      private:
        struct Slot {
            std::string path;
            std::optional<etg::ValueType> valueType;
            std::string_view slot = "argument";
            int depth = 1;
            std::string textForm;
        };

        void appendText(std::vector<PhrasePart>& phraseParts, std::string_view text, const Slot* owner) const;

        void appendCall(std::vector<PhrasePart>& phraseParts,
                        const etg::Call& call,
                        std::string_view path,
                        const Slot* owner,
                        int depth) const;

        // The expression's own words belong to the slot (its text form is filled in here).
        void appendArgument(std::vector<PhrasePart>& phraseParts, const etg::Expression& expression, Slot slot) const;

        void appendVariable(std::vector<PhrasePart>& phraseParts,
                            const etg::VariableReference& variableReference,
                            Slot slot) const;

        // A child with its own slot, in parentheses (owned by the parent) when it is not simple.
        void appendChild(std::vector<PhrasePart>& phraseParts,
                         const etg::Expression& expression,
                         const Slot& owner,
                         Slot slot) const;

        // An operand of a binary operator: a child (appendChild), except under "and" or "or", where a call and the
        // same operator again need no parentheses (a or b or c reads flat, not ((a or b) or c)).
        void appendOperand(std::vector<PhrasePart>& phraseParts,
                           const etg::Expression& expression,
                           const Slot& owner,
                           Slot slot,
                           etg::BinaryOperator binaryOperator) const;

        const etg::TriggerMap& triggerMap;
        const etg::FunctionTable& functionTable;
    };
}
