#pragma once

#include "constness.h"
#include "expression_facts.h"

#include "end_triggers/arithmetic.h"
#include "end_triggers/check_options.h"
#include "end_triggers/error.h"
#include "end_triggers/printer.h"
#include "end_triggers/source_span_tree.h"
#include "end_triggers/trigger_map.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace etg {

    // One check of one trigger set: walks the tree and its positions side by side (the shapes of
    // source_span_tree.h) and collects the errors in file order.
    class CheckPass {
      public:
        CheckPass(const TriggerMap& triggerMap, const SourceSpanTree& sourceSpanTree, const CheckOptions& checkOptions);

        std::vector<Error> run();

      private:
        // The folded values of a builtin's arguments (min, max, clamp).
        using FoldedArguments = std::array<std::int32_t, 3>;

        const TriggerMap& triggerMap;
        const SourceSpanTree& sourceSpanTree;
        const FunctionTable& functionTable;
        Game game;
        const MapNames& mapNames;
        Printer printer;
        Arithmetic arithmetic;
        std::vector<Error> errors;
        std::optional<std::size_t> currentTriggerIndex;
        Responses providedResponses = Responses::none;

        void report(ErrorKind errorKind, SourceSpan sourceSpan, std::string message);

        const Variable* findUserVariable(std::string_view name) const;

        bool hasTrigger(std::string_view name) const;

        bool hasCategory(std::string_view name) const;

        void checkCategories();

        void checkVariables();

        void checkPredefinedInitialValues();

        void checkTrigger(const Trigger& trigger, const SourceSpanTree& triggerTree);

        // The event responses every event gives (none without events).
        Responses responsesOfEvents(const Trigger& trigger) const;

        void checkActions(const std::vector<Action>& actions, const SourceSpanTree& blockTree);

        // set Variable = value, or a predefined variable's initial value (constant keys): returns
        // the facts of the value.
        ExpressionFacts checkWrite(const VariableReference& variableReference,
                                   const SourceSpanTree& referenceTree,
                                   const Expression& expression,
                                   const SourceSpanTree& expressionTree,
                                   SourceSpan statementSourceSpan,
                                   bool userVariableAllowed,
                                   bool constantKeys);

        void checkPredefinedKeys(const PredefinedVariableEntry& predefinedVariableEntry,
                                 const VariableReference& variableReference,
                                 const SourceSpanTree& referenceTree,
                                 SourceSpan sourceSpan,
                                 bool constantKeys);

        // A call standing as a line: an event or an action.
        void checkStatementCall(const Call& call, const SourceSpanTree& callTree, FunctionKind functionKind);

        // Checks the arguments; returns the weakest constness of them (folded when there are none)
        // and the folded values of the first ones.
        Constness checkArguments(const FunctionEntry& functionEntry,
                                 const Call& call,
                                 const SourceSpanTree& callTree,
                                 FoldedArguments* foldedArguments);

        // A name argument: a text in quotes that names something that exists.
        void checkName(NameKind nameKind, const Expression& argumentExpression, SourceSpan argumentSourceSpan);

        // unit_type(""): a call of a function whose unit type name parameter gets "".
        bool isEveryType(const FunctionEntry& functionEntry, const Call& call) const;

        ExpressionFacts checkExpression(const Expression& expression,
                                        const SourceSpanTree& expressionTree,
                                        bool everyTypeAllowed = false);

        ExpressionFacts checkNode(const IntegerLiteral& integerLiteral, const Expression&, const SourceSpanTree&, bool);

        ExpressionFacts checkNode(const BooleanLiteral& booleanLiteral, const Expression&, const SourceSpanTree&, bool);

        ExpressionFacts checkNode(const TextLiteral& textLiteral, const Expression&, const SourceSpanTree&, bool);

        ExpressionFacts checkNode(const VariableReference& variableReference,
                                  const Expression& expression,
                                  const SourceSpanTree& expressionTree,
                                  bool);

        ExpressionFacts checkNode(const Call& call,
                                  const Expression& expression,
                                  const SourceSpanTree& expressionTree,
                                  bool everyTypeAllowed);

        ExpressionFacts checkNode(const UnaryOperation& unaryOperation,
                                  const Expression& expression,
                                  const SourceSpanTree& expressionTree,
                                  bool);

        ExpressionFacts checkNode(const BinaryOperation& binaryOperation,
                                  const Expression& expression,
                                  const SourceSpanTree& expressionTree,
                                  bool);

        // A builtin of folded integer arguments.
        static std::int32_t fold(Builtin builtin, const FoldedArguments& foldedArguments);
    };
}
